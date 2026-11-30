#ifndef LEWAY_K10_DISPLAY_H
#define LEWAY_K10_DISPLAY_H

// 0 = Vertical Retrato + Aura (240x320: LeWay + Nome da Presenca + Retrato circular na Aura pulsante + Estado)
// 1 = Horizontal BMO (320x240 deitada: apenas olhos vivos + boquinha sincronizada com a fala)
#ifndef LEWAY_LANDSCAPE_EYES
#define LEWAY_LANDSCAPE_EYES 0
#endif

#define LEWAY_K10_UI_VERSION "3.5-portraits-xl"

#include "display/lcd_display.h"
#include <lvgl.h>
#include <cstdint>
#include <functional>
#include <string>

/**
 * LewayK10Display — Interface LVGL 100% personalizada LeWay para UNIHIKER K10
 *
 * Modos selecionáveis em compilação (LEWAY_LANDSCAPE_EYES):
 * - 0 (Vertical Retrato + Aura 240x320): Paleta Freijó (#2B1E16), "LeWay" discreto e nome
 *   da Presença no topo, retrato artesanal circular de cada Presença no centro da Aura
 *   orgânica pulsante e apenas o estado simples abaixo ("Em espera", "Ouvindo", "Pensando",
 *   "Falando"), sem texto de fala.
 * - 1 (Horizontal BMO 320x240): Tela deitada limpa absoluta (zero barra, zero texto),
 *   apenas olhos expressivos que olham para os lados/piscam e boquinha inspirada no BMO
 *   sincronizada com a fala e as emoções.
 */
class LewayK10Display : public SpiLcdDisplay {
public:
    using RgbColorCallback = std::function<void(uint8_t r, uint8_t g, uint8_t b)>;
    using LampModeCallback = std::function<void(bool enabled, uint8_t r, uint8_t g, uint8_t b)>;

    LewayK10Display(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel,
                    int width, int height, int offset_x, int offset_y,
                    bool mirror_x, bool mirror_y, bool swap_xy);
    ~LewayK10Display() override;

    void SetRgbColorCallback(RgbColorCallback cb) { rgb_cb_ = std::move(cb); }
    void SetLampModeCallback(LampModeCallback cb) { lamp_cb_ = std::move(cb); }

    void SetupUI() override;
    void SetStatus(const char* status) override;
    void ShowNotification(const char* notification, int duration_ms = 3000) override;
    void ShowNotification(const std::string& notification, int duration_ms = 3000) override;
    bool SetEmotion(const char* emotion) override;
    void SetChatMessage(const char* role, const char* content) override;
    void RemoveChatMessage(const char* role, const char* content) override;
    void ClearChatMessages() override;
    void SetPreviewImage(std::unique_ptr<LvglImage> image) override;
    void SetTheme(Theme* theme) override;
    void SetHideSubtitle(bool hide) override;

private:
    enum class VisualMood {
        Neutral,
        Happy,
        Laughing,
        Thinking,
        Questioning,
        Surprised,
        Sad,
        Loving,
        Sleepy,
        Grumpy,
        Observing,
        Measuring,
    };

    enum class VoiceState {
        Idle,
        Connecting,
        Listening,
        Thinking,
        Speaking,
    };

    enum class MouthMode {
        SmileArc,    // Sorrisinho curvo BMO (U)
        OpenD,       // Boquinha aberta em "D" deitado (falando / rindo) com linguinha
        OpenO,       // Boquinha em "O" (surpreso / sílaba redonda / cochilando)
        FlatSide,    // Tracinho lateral (pensando / curioso)
        SadArc,      // Arco invertido triste
    };

    struct PresenceTheme {
        const char* id;
        const char* display_name;
        uint32_t outer_hex;
        uint32_t mid_hex;
        uint32_t core_hex;
        uint8_t led_r;
        uint8_t led_g;
        uint8_t led_b;
    };

    struct FaceFrameCache {
        int lw = -1, lh = -1, lx = 999, ly = 999, lrad = -1;
        int rw = -1, rh = -1, rx = 999, ry = 999, rrad = -1;
        int l_top_h = -1, r_top_h = -1;
        int l_bot_h = -1, r_bot_h = -1;
        int gaze_x = 999, gaze_y = 999;
        bool glint_vis = true;
        bool cheeks_vis = false;
        int glint_big = -1;

        int mouth_mode = -1;
        int mw = -1, mh = -1, mx = 999, my = 999;
        bool tongue_vis = false;
    };

    // Elementos LVGL comuns
    lv_obj_t* leway_root_ = nullptr;
    lv_obj_t* header_brand_label_ = nullptr;
    lv_obj_t* presence_name_label_ = nullptr;

    // Aura orgânica + retrato circular da Presença (vertical)
    lv_obj_t* aura_stage_ = nullptr;
    lv_obj_t* aura_outer_ = nullptr;
    lv_obj_t* aura_mid_ = nullptr;
    lv_obj_t* aura_core_ = nullptr;
    lv_obj_t* portrait_img_ = nullptr;
    lv_image_dsc_t active_portrait_dsc_ = {};

    // Olhos expressivos (vertical e horizontal BMO)
    lv_obj_t* eye_left_ = nullptr;
    lv_obj_t* eye_right_ = nullptr;
    lv_obj_t* eye_left_glint_main_ = nullptr;
    lv_obj_t* eye_left_glint_sub_ = nullptr;
    lv_obj_t* eye_right_glint_main_ = nullptr;
    lv_obj_t* eye_right_glint_sub_ = nullptr;
    lv_obj_t* lid_top_left_ = nullptr;
    lv_obj_t* lid_top_right_ = nullptr;
    lv_obj_t* lid_bot_left_ = nullptr;
    lv_obj_t* lid_bot_right_ = nullptr;
    lv_obj_t* cheek_left_ = nullptr;
    lv_obj_t* cheek_right_ = nullptr;

    // Boquinha estilo BMO (horizontal deitada)
    lv_obj_t* mouth_box_ = nullptr;
    lv_obj_t* mouth_shape_ = nullptr;
    lv_obj_t* mouth_inner_ = nullptr;
    lv_obj_t* mouth_top_lip_ = nullptr;
    lv_obj_t* mouth_tongue_ = nullptr;

    // Palavra simples de estado na base vertical ("Em espera", "Ouvindo", "Pensando", "Falando")
    lv_obj_t* state_word_label_ = nullptr;

    lv_timer_t* anim_timer_ = nullptr;

    // Estado de animação (inteiro puro, cache completo para 0 redraw redundante no SPI)
    uint32_t accent_hex_ = 0xF2B15C;
    VisualMood current_mood_ = VisualMood::Happy;
    VoiceState voice_state_ = VoiceState::Idle;
    uint32_t anim_tick_ = 0;
    uint32_t idle_ticks_ = 0;
    uint32_t next_blink_tick_ = 28;
    uint32_t next_gaze_tick_ = 20;
    int blink_phase_ = 0;      // 0 = aberto, >0 = piscando (suporta piscada dupla)
    int wake_anim_ticks_ = 0;  // pulinho feliz ao despertar
    int error_shake_ticks_ = 0;
    int gaze_x_ = 0;
    int gaze_y_ = 0;
    int target_gaze_x_ = 0;
    int target_gaze_y_ = 0;
    int last_outer_d_ = 192;
    int last_mid_d_ = 166;
    int last_core_d_ = 142;
    std::string active_state_word_;
    FaceFrameCache face_cache_;

    RgbColorCallback rgb_cb_;
    LampModeCallback lamp_cb_;

    static void AnimTimerCb(lv_timer_t* timer);
    void TickAnimation();
    void ApplyPresenceTheme(const std::string& presence_id, bool update_leds);
    void UpdateStateWordLabel(bool force = false);
    const char* PickSingleStateWord() const;
    void RenderBmoFace(bool force = false);
    void RenderBmoMouth(MouthMode mode, int w, int h, int x, int y, bool tongue_vis, bool force);
    void ApplyPortraitMoodGeometry(bool blinking);
    void UpdateAuraSizes(int outer_d, int mid_d, int core_d);
};

#endif  // LEWAY_K10_DISPLAY_H
