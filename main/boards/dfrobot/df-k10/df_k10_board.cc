#include "wifi_board.h"
#include "k10_audio_codec.h"
#include "leway_k10_display.h"
#include "esp_lcd_ili9341.h"
#include "led_control.h"
#include "mcp_server.h"
#include "application.h"
#include "button.h"
#include "config.h"
#include "esp_video.h"
#include "led/circular_strip.h"
#include "assets/lang_config.h"

#include <esp_log.h>
#include <esp_idf_version.h>
#include <esp_lcd_panel_vendor.h>
#include <driver/i2c_master.h>
#include <driver/spi_common.h>
#include "esp_io_expander_tca95xx_16bit.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#define TAG "DF-K10-LEWAY"

/**
 * AbajurCircularStrip — Extensão segura do CircularStrip para Modo Abajur na K10.
 * Quando lamp_locked_ está ativo, transições de estado (Speaking/Listening/Idle)
 * NÃO sobrescrevem a cor escolhida pelo usuário, mantendo os 3 LEDs RGB acesos fixos.
 */
class AbajurCircularStrip : public CircularStrip {
private:
    bool lamp_locked_ = false;
    StripColor lamp_color_ = {0, 0, 0};

public:
    using CircularStrip::CircularStrip;

    void SetLampColor(uint8_t r, uint8_t g, uint8_t b) {
        lamp_locked_ = true;
        lamp_color_ = {r, g, b};
        SetAllColor(lamp_color_);
        ESP_LOGI(TAG, "Modo Abajur travado: RGB(%u,%u,%u)", r, g, b);
    }

    void ClearLampMode() {
        lamp_locked_ = false;
        ESP_LOGI(TAG, "Modo Abajur desativado — voltando ao LED automatico");
        CircularStrip::OnStateChanged();
    }

    bool IsLampLocked() const { return lamp_locked_; }

    void OnStateChanged() override {
        if (lamp_locked_) {
            SetAllColor(lamp_color_);
            return;
        }
        CircularStrip::OnStateChanged();
    }
};

/**
 * K10SensorReader — Leitura I2C segura (sem travamento e sem crash) dos sensores
 * integrados na UNIHIKER K10:
 *  - AHT20 (0x38): Temperatura (°C) e Umidade relativa (%)
 *  - LTR-303ALS (0x29): Luminosidade ambiente (Lux + classificação)
 *  - SC7A20H (0x19): Acelerômetro 3 eixos (orientação física da K10)
 */
class K10SensorReader {
private:
    static constexpr uint16_t kAddrAht20 = 0x38;
    static constexpr uint16_t kAddrLtr303 = 0x29;
    static constexpr uint16_t kAddrSc7a20 = 0x19;
    static constexpr int kI2cTimeoutMs = 200;

    i2c_master_bus_handle_t bus_;
    i2c_master_dev_handle_t aht20_dev_ = nullptr;
    i2c_master_dev_handle_t ltr303_dev_ = nullptr;
    i2c_master_dev_handle_t sc7a20_dev_ = nullptr;
    bool aht20_inited_ = false;
    bool ltr303_inited_ = false;
    bool sc7a20_inited_ = false;

    bool EnsureDevice(uint16_t addr, i2c_master_dev_handle_t* handle) {
        if (*handle != nullptr) return true;
        if (bus_ == nullptr) return false;
        i2c_device_config_t dev_cfg = {};
        dev_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
        dev_cfg.device_address = addr;
        dev_cfg.scl_speed_hz = 100000;
        esp_err_t err = i2c_master_bus_add_device(bus_, &dev_cfg, handle);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "I2C add device 0x%02X falhou: %s", addr, esp_err_to_name(err));
            *handle = nullptr;
            return false;
        }
        return true;
    }

public:
    explicit K10SensorReader(i2c_master_bus_handle_t bus) : bus_(bus) {}

    bool ReadAht20(float& temp_c, float& humidity_pct) {
        if (!EnsureDevice(kAddrAht20, &aht20_dev_)) return false;

        if (!aht20_inited_) {
            uint8_t status = 0;
            if (i2c_master_receive(aht20_dev_, &status, 1, kI2cTimeoutMs) == ESP_OK) {
                if ((status & 0x08) == 0) {
                    const uint8_t init_cmd[3] = {0xBE, 0x08, 0x00};
                    i2c_master_transmit(aht20_dev_, init_cmd, sizeof(init_cmd), kI2cTimeoutMs);
                    vTaskDelay(pdMS_TO_TICKS(15));
                }
                aht20_inited_ = true;
            }
        }

        const uint8_t trig_cmd[3] = {0xAC, 0x33, 0x00};
        if (i2c_master_transmit(aht20_dev_, trig_cmd, sizeof(trig_cmd), kI2cTimeoutMs) != ESP_OK) {
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(85));

        uint8_t data[6] = {0};
        if (i2c_master_receive(aht20_dev_, data, sizeof(data), kI2cTimeoutMs) != ESP_OK) {
            return false;
        }
        // Se ainda estiver ocupado (bit 7 = 1), aguarda mais 25ms uma vez
        if (data[0] & 0x80) {
            vTaskDelay(pdMS_TO_TICKS(25));
            if (i2c_master_receive(aht20_dev_, data, sizeof(data), kI2cTimeoutMs) != ESP_OK) {
                return false;
            }
        }

        uint32_t raw_hum = (static_cast<uint32_t>(data[1]) << 12) |
                           (static_cast<uint32_t>(data[2]) << 4) |
                           (static_cast<uint32_t>(data[3]) >> 4);
        uint32_t raw_temp = ((static_cast<uint32_t>(data[3] & 0x0F)) << 16) |
                            (static_cast<uint32_t>(data[4]) << 8) |
                            static_cast<uint32_t>(data[5]);

        humidity_pct = (static_cast<float>(raw_hum) * 100.0f) / 1048576.0f;
        temp_c = (static_cast<float>(raw_temp) * 200.0f) / 1048576.0f - 50.0f;

        if (humidity_pct < 0.0f) humidity_pct = 0.0f;
        if (humidity_pct > 100.0f) humidity_pct = 100.0f;
        return (temp_c > -40.0f && temp_c < 85.0f);
    }

    bool ReadLtr303(int& lux_out, const char*& level_out) {
        if (!EnsureDevice(kAddrLtr303, &ltr303_dev_)) return false;

        if (!ltr303_inited_) {
            // ALS_CONTR (0x80) = 0x01 -> Active mode, Gain 1x
            const uint8_t cfg[2] = {0x80, 0x01};
            if (i2c_master_transmit(ltr303_dev_, cfg, sizeof(cfg), kI2cTimeoutMs) != ESP_OK) {
                return false;
            }
            // ALS_MEAS_RATE (0x85) = 0x03 -> 100ms integration, 500ms repeat
            const uint8_t rate[2] = {0x85, 0x03};
            i2c_master_transmit(ltr303_dev_, rate, sizeof(rate), kI2cTimeoutMs);
            vTaskDelay(pdMS_TO_TICKS(120));
            ltr303_inited_ = true;
        }

        const uint8_t reg_start = 0x88;
        uint8_t buf[4] = {0};
        if (i2c_master_transmit_receive(ltr303_dev_, &reg_start, 1, buf, sizeof(buf),
                                        kI2cTimeoutMs) != ESP_OK) {
            return false;
        }

        uint16_t ch1 = static_cast<uint16_t>(buf[0]) | (static_cast<uint16_t>(buf[1]) << 8);
        uint16_t ch0 = static_cast<uint16_t>(buf[2]) | (static_cast<uint16_t>(buf[3]) << 8);
        float sum = static_cast<float>(ch0) + static_cast<float>(ch1);
        float lux = 0.0f;
        if (sum > 0.0f) {
            float ratio = static_cast<float>(ch1) / sum;
            if (ratio < 0.45f) {
                lux = 1.7743f * ch0 + 1.1059f * ch1;
            } else if (ratio < 0.64f) {
                lux = 4.2785f * ch0 - 1.9548f * ch1;
            } else if (ratio < 0.85f) {
                lux = 0.5926f * ch0 + 0.1185f * ch1;
            } else {
                lux = 0.0f;
            }
        }
        if (lux < 0.0f) lux = 0.0f;
        lux_out = static_cast<int>(lux + 0.5f);

        if (lux_out < 12) {
            level_out = "escuro";
        } else if (lux_out < 85) {
            level_out = "meia_luz";
        } else if (lux_out < 400) {
            level_out = "iluminado";
        } else {
            level_out = "muito_claro";
        }
        return true;
    }

    bool ReadSc7a20(const char*& orientation_out, int& ax_out, int& ay_out, int& az_out) {
        if (!EnsureDevice(kAddrSc7a20, &sc7a20_dev_)) return false;

        if (!sc7a20_inited_) {
            // CTRL_REG1 (0x20) = 0x57 -> 100Hz, X/Y/Z ativos
            const uint8_t cfg[2] = {0x20, 0x57};
            if (i2c_master_transmit(sc7a20_dev_, cfg, sizeof(cfg), kI2cTimeoutMs) != ESP_OK) {
                return false;
            }
            vTaskDelay(pdMS_TO_TICKS(15));
            sc7a20_inited_ = true;
        }

        const uint8_t reg_auto = 0x28 | 0x80;  // OUT_X_L com auto-incremento
        uint8_t raw[6] = {0};
        if (i2c_master_transmit_receive(sc7a20_dev_, &reg_auto, 1, raw, sizeof(raw),
                                        kI2cTimeoutMs) != ESP_OK) {
            return false;
        }

        int16_t rx = static_cast<int16_t>((static_cast<uint16_t>(raw[1]) << 8) | raw[0]) >> 4;
        int16_t ry = static_cast<int16_t>((static_cast<uint16_t>(raw[3]) << 8) | raw[2]) >> 4;
        int16_t rz = static_cast<int16_t>((static_cast<uint16_t>(raw[5]) << 8) | raw[4]) >> 4;
        ax_out = rx;
        ay_out = ry;
        az_out = rz;

        int abx = std::abs(rx);
        int aby = std::abs(ry);
        int abz = std::abs(rz);

        if (abz >= abx && abz >= aby) {
            orientation_out = (rz >= 0) ? "deitada_tela_cima" : "deitada_tela_baixo";
        } else if (aby >= abx) {
            orientation_out = (ry >= 0) ? "de_cabeca_para_baixo" : "em_pe";
        } else {
            orientation_out = (rx >= 0) ? "de_lado_direito" : "de_lado_esquerdo";
        }
        return true;
    }

    std::string ReadAllJson() {
        float temp_c = 0.0f;
        float hum_pct = 0.0f;
        int lux = 0;
        const char* light_level = "desconhecido";
        const char* orientation = "desconhecida";
        int ax = 0, ay = 0, az = 0;

        bool has_aht = ReadAht20(temp_c, hum_pct);
        bool has_ltr = ReadLtr303(lux, light_level);
        bool has_acc = ReadSc7a20(orientation, ax, ay, az);

        char buf[320];
        int pos = std::snprintf(buf, sizeof(buf), "{\"ok\":%s",
                                (has_aht || has_ltr || has_acc) ? "true" : "false");
        if (has_aht) {
            pos += std::snprintf(buf + pos, sizeof(buf) - pos,
                                 ",\"temperatura_c\":%.1f,\"umidade_pct\":%.1f", temp_c, hum_pct);
        }
        if (has_ltr) {
            pos += std::snprintf(buf + pos, sizeof(buf) - pos,
                                 ",\"luz_lux\":%d,\"luz_ambiente\":\"%s\"", lux, light_level);
        }
        if (has_acc) {
            pos += std::snprintf(buf + pos, sizeof(buf) - pos,
                                 ",\"orientacao\":\"%s\",\"ax\":%d,\"ay\":%d,\"az\":%d",
                                 orientation, ax, ay, az);
        }
        std::snprintf(buf + pos, sizeof(buf) - pos, "}");
        ESP_LOGI(TAG, "Sensores K10 lidos: %s", buf);
        return std::string(buf);
    }
};

class Df_K10Board : public WifiBoard {
private:
    i2c_master_bus_handle_t i2c_bus_;
    esp_io_expander_handle_t io_expander;
    LewayK10Display* display_;
    button_handle_t btn_a;
    button_handle_t btn_b;
    EspVideo* camera_;
    button_driver_t* btn_a_driver_ = nullptr;
    button_driver_t* btn_b_driver_ = nullptr;
    AbajurCircularStrip* led_strip_;
    K10SensorReader* sensor_reader_ = nullptr;

    static Df_K10Board* instance_;

    void InitializeI2c() {
        i2c_master_bus_config_t i2c_bus_cfg = {
            .i2c_port = (i2c_port_t)1,
            .sda_io_num = AUDIO_CODEC_I2C_SDA_PIN,
            .scl_io_num = AUDIO_CODEC_I2C_SCL_PIN,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .intr_priority = 0,
            .trans_queue_depth = 0,
            .flags = {
                .enable_internal_pullup = 1,
            },
        };
        ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_bus_cfg, &i2c_bus_));
    }

    void InitializeSpi() {
        spi_bus_config_t buscfg = {};
        buscfg.mosi_io_num = GPIO_NUM_21;
        buscfg.miso_io_num = GPIO_NUM_NC;
        buscfg.sclk_io_num = GPIO_NUM_12;
        buscfg.quadwp_io_num = GPIO_NUM_NC;
        buscfg.quadhd_io_num = GPIO_NUM_NC;
        buscfg.max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
        ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &buscfg, SPI_DMA_CH_AUTO));
    }

    uint8_t IoExpanderGetLevel(uint16_t pin_mask) {
        uint32_t pin_val = 0;
        esp_io_expander_get_level(io_expander, DRV_IO_EXP_INPUT_MASK, &pin_val);
        pin_mask &= DRV_IO_EXP_INPUT_MASK;
        return (uint8_t)((pin_val & pin_mask) ? 1 : 0);
    }

    void InitializeIoExpander() {
        esp_io_expander_new_i2c_tca95xx_16bit(
            i2c_bus_, ESP_IO_EXPANDER_I2C_TCA9555_ADDRESS_000, &io_expander);
        esp_io_expander_set_dir(io_expander, IO_EXPANDER_PIN_NUM_0 | IO_EXPANDER_PIN_NUM_1,
                                IO_EXPANDER_OUTPUT);
        esp_io_expander_set_level(io_expander, IO_EXPANDER_PIN_NUM_0 | IO_EXPANDER_PIN_NUM_1, 0);
        vTaskDelay(100 / portTICK_PERIOD_MS);
        esp_io_expander_set_level(io_expander, IO_EXPANDER_PIN_NUM_0 | IO_EXPANDER_PIN_NUM_1, 1);
        esp_io_expander_set_dir(io_expander, DRV_IO_EXP_INPUT_MASK, IO_EXPANDER_INPUT);
    }

    void InitializeButtons() {
        instance_ = this;

        // Botão A: clique curto = falar/parar | segurar 1s = abaixar volume (-10%)
        button_config_t btn_a_config = {
            .long_press_time = 1000,
            .short_press_time = 0,
        };
        btn_a_driver_ = (button_driver_t*)calloc(1, sizeof(button_driver_t));
        btn_a_driver_->enable_power_save = false;
        btn_a_driver_->get_key_level = [](button_driver_t* button_driver) -> uint8_t {
            return !instance_->IoExpanderGetLevel(IO_EXPANDER_PIN_NUM_2);
        };
        ESP_ERROR_CHECK(iot_button_create(&btn_a_config, btn_a_driver_, &btn_a));
        iot_button_register_cb(btn_a, BUTTON_SINGLE_CLICK, nullptr,
                               [](void* button_handle, void* usr_data) {
                                   auto self = static_cast<Df_K10Board*>(usr_data);
                                   auto& app = Application::GetInstance();
                                   if (app.GetDeviceState() == kDeviceStateStarting) {
                                       self->EnterWifiConfigMode();
                                       return;
                                   }
                                   app.ToggleChatState();
                               },
                               this);
        iot_button_register_cb(btn_a, BUTTON_LONG_PRESS_START, nullptr,
                               [](void* button_handle, void* usr_data) {
                                   auto self = static_cast<Df_K10Board*>(usr_data);
                                   auto codec = self->GetAudioCodec();
                                   auto volume = codec->output_volume() - 10;
                                   if (volume < 0) volume = 0;
                                   codec->SetOutputVolume(volume);
                                   self->GetDisplay()->ShowNotification("Volume: " +
                                                                        std::to_string(volume) + "%");
                               },
                               this);

        // Botão B: clique curto = falar/parar | segurar 1s = aumentar volume (+10%)
        button_config_t btn_b_config = {
            .long_press_time = 1000,
            .short_press_time = 0,
        };
        btn_b_driver_ = (button_driver_t*)calloc(1, sizeof(button_driver_t));
        btn_b_driver_->enable_power_save = false;
        btn_b_driver_->get_key_level = [](button_driver_t* button_driver) -> uint8_t {
            return !instance_->IoExpanderGetLevel(IO_EXPANDER_PIN_NUM_12);
        };
        ESP_ERROR_CHECK(iot_button_create(&btn_b_config, btn_b_driver_, &btn_b));
        iot_button_register_cb(btn_b, BUTTON_SINGLE_CLICK, nullptr,
                               [](void* button_handle, void* usr_data) {
                                   auto self = static_cast<Df_K10Board*>(usr_data);
                                   auto& app = Application::GetInstance();
                                   if (app.GetDeviceState() == kDeviceStateStarting) {
                                       self->EnterWifiConfigMode();
                                       return;
                                   }
                                   app.ToggleChatState();
                               },
                               this);
        iot_button_register_cb(btn_b, BUTTON_LONG_PRESS_START, nullptr,
                               [](void* button_handle, void* usr_data) {
                                   auto self = static_cast<Df_K10Board*>(usr_data);
                                   auto codec = self->GetAudioCodec();
                                   auto volume = codec->output_volume() + 10;
                                   if (volume > 100) volume = 100;
                                   codec->SetOutputVolume(volume);
                                   self->GetDisplay()->ShowNotification("Volume: " +
                                                                        std::to_string(volume) + "%");
                               },
                               this);
    }

    void InitializeCamera() {
        static esp_cam_ctlr_dvp_pin_config_t dvp_pin_config = {
            .data_width = CAM_CTLR_DATA_WIDTH_8,
            .data_io = {
                [0] = CAMERA_PIN_D2,
                [1] = CAMERA_PIN_D3,
                [2] = CAMERA_PIN_D4,
                [3] = CAMERA_PIN_D5,
                [4] = CAMERA_PIN_D6,
                [5] = CAMERA_PIN_D7,
                [6] = CAMERA_PIN_D8,
                [7] = CAMERA_PIN_D9,
            },
            .vsync_io = CAMERA_PIN_VSYNC,
            .de_io = CAMERA_PIN_HREF,
            .pclk_io = CAMERA_PIN_PCLK,
            .xclk_io = CAMERA_PIN_XCLK,
        };
        esp_video_init_sccb_config_t sccb_config = {
            .init_sccb = false,
            .i2c_handle = i2c_bus_,
            .freq = 100000,
        };
        esp_video_init_dvp_config_t dvp_config = {
            .sccb_config = sccb_config,
            .reset_pin = CAMERA_PIN_RESET,
            .pwdn_pin = CAMERA_PIN_PWDN,
            .dvp_pin = dvp_pin_config,
            .xclk_freq = XCLK_FREQ_HZ,
        };
        esp_video_init_config_t video_config = {
            .dvp = &dvp_config,
        };
        camera_ = new EspVideo(video_config);
    }

    void InitializeIli9341Display() {
        esp_lcd_panel_io_handle_t panel_io = nullptr;
        esp_lcd_panel_handle_t panel = nullptr;

        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = GPIO_NUM_14;
        io_config.dc_gpio_num = GPIO_NUM_13;
        io_config.spi_mode = 0;
        io_config.pclk_hz = 40 * 1000 * 1000;
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI3_HOST, &io_config, &panel_io));

        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = GPIO_NUM_NC;
        panel_config.bits_per_pixel = 16;
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(6, 0, 0)
        panel_config.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR;
#else
        panel_config.color_space = ESP_LCD_COLOR_SPACE_BGR;
#endif
        ESP_ERROR_CHECK(esp_lcd_new_panel_ili9341(panel_io, &panel_config, &panel));
        ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
        ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
        ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, DISPLAY_BACKLIGHT_OUTPUT_INVERT));
#if LEWAY_LANDSCAPE_EYES
        constexpr int disp_w = DISPLAY_HEIGHT;
        constexpr int disp_h = DISPLAY_WIDTH;
        constexpr bool disp_swap_xy = !DISPLAY_SWAP_XY;
        constexpr bool disp_mirror_x = DISPLAY_MIRROR_X;
        constexpr bool disp_mirror_y = !DISPLAY_MIRROR_Y;
#else
        constexpr int disp_w = DISPLAY_WIDTH;
        constexpr int disp_h = DISPLAY_HEIGHT;
        constexpr bool disp_swap_xy = DISPLAY_SWAP_XY;
        constexpr bool disp_mirror_x = DISPLAY_MIRROR_X;
        constexpr bool disp_mirror_y = DISPLAY_MIRROR_Y;
#endif
        ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel, disp_swap_xy));
        ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, disp_mirror_x, disp_mirror_y));
        ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));

        // Tela 100% personalizada LeWay Presença (Vertical Clean ou Horizontal Só Olhos)
        display_ = new LewayK10Display(
            panel_io, panel, disp_w, disp_h, DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y,
            disp_mirror_x, disp_mirror_y, disp_swap_xy);
    }

    void InitializeIot() {
        led_strip_ = new AbajurCircularStrip(BUILTIN_LED_GPIO, 3);
        new LedStripControl(led_strip_);

        // Sincroniza os 3 LEDs RGB da K10 com a cor assinatura de cada Presença LeWay
        // e permite travar uma cor fixa (Modo Abajur) imune a mudanças de estado
        if (display_ != nullptr && led_strip_ != nullptr) {
            display_->SetRgbColorCallback([this](uint8_t r, uint8_t g, uint8_t b) {
                if (!led_strip_->IsLampLocked()) {
                    led_strip_->SetAllColor({r, g, b});
                }
            });
            display_->SetLampModeCallback([this](bool enabled, uint8_t r, uint8_t g, uint8_t b) {
                if (enabled) {
                    led_strip_->SetLampColor(r, g, b);
                } else {
                    led_strip_->ClearLampMode();
                }
            });
        }

        // Sensores integrados da UNIHIKER K10 (AHT20 temperatura/umidade, LTR303 luz, SC7A20H orientação)
        sensor_reader_ = new K10SensorReader(i2c_bus_);
        auto& mcp_server = McpServer::GetInstance();
        mcp_server.AddTool(
            "self.k10.get_sensors",
            "Read UNIHIKER K10 onboard sensors: room temperature (C), humidity (%), ambient light (lux) and board orientation.",
            PropertyList(),
            [this](const PropertyList&) -> ReturnValue {
                if (sensor_reader_ == nullptr) {
                    return std::string("{\"ok\":false}");
                }
                return sensor_reader_->ReadAllJson();
            });
    }

public:
    Df_K10Board() {
        InitializeI2c();
        InitializeIoExpander();
        InitializeSpi();
        InitializeIli9341Display();
        InitializeButtons();
        InitializeIot();
        InitializeCamera();
    }

    virtual Led* GetLed() override { return led_strip_; }

    virtual AudioCodec* GetAudioCodec() override {
        static K10AudioCodec audio_codec(
            i2c_bus_, AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE, AUDIO_I2S_GPIO_MCLK,
            AUDIO_I2S_GPIO_BCLK, AUDIO_I2S_GPIO_WS, AUDIO_I2S_GPIO_DOUT, AUDIO_I2S_GPIO_DIN,
            AUDIO_CODEC_PA_PIN, AUDIO_CODEC_ES8311_ADDR, AUDIO_CODEC_ES7210_ADDR,
            AUDIO_INPUT_REFERENCE);
        return &audio_codec;
    }

    virtual Camera* GetCamera() override { return camera_; }

    virtual Display* GetDisplay() override { return display_; }
};

DECLARE_BOARD(Df_K10Board);
Df_K10Board* Df_K10Board::instance_ = nullptr;
