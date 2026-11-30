#include "leway_k10_display.h"

#if !LEWAY_LANDSCAPE_EYES
#include "leway_k10_portraits.h"
#endif

#include "display/lvgl_display/lvgl_theme.h"
#include <esp_log.h>
#include <cstdlib>
#include <cstring>

#define TAG "LewayK10Display"

namespace {
#if LEWAY_LANDSCAPE_EYES
constexpr uint32_t kBgObsidianHex = 0x0C0908;
constexpr uint32_t kMouthInnerHex = 0x1A0E0C;
constexpr uint32_t kTongueCoralHex = 0xE87474;
constexpr uint32_t kGlintWhiteHex = 0xFFF8EE;
constexpr uint32_t kBlushWarmHex = 0x8F3C46;

int StepToward(int current, int target, int step) {
    if (current < target) {
        int next = current + step;
        return next > target ? target : next;
    }
    if (current > target) {
        int next = current - step;
        return next < target ? target : next;
    }
    return current;
}
#else
constexpr uint32_t kBgFreijoHex = 0x2B1E16;
constexpr uint32_t kCardDarkHex = 0x211610;
constexpr uint32_t kTextCreamHex = 0xF5EFE6;
constexpr uint32_t kTextMutedHex = 0xD4C6B4;
#endif
}  // namespace

LewayK10Display::LewayK10Display(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel,
                                 int width, int height, int offset_x, int offset_y,
                                 bool mirror_x, bool mirror_y, bool swap_xy)
    : SpiLcdDisplay(panel_io, panel, width, height, offset_x, offset_y, mirror_x, mirror_y,
                    swap_xy) {}

LewayK10Display::~LewayK10Display() {
    if (anim_timer_ != nullptr) {
        lv_timer_delete(anim_timer_);
        anim_timer_ = nullptr;
    }
}

void LewayK10Display::SetupUI() {
    if (setup_ui_called_) {
        return;
    }
    Display::SetupUI();
    DisplayLockGuard lock(this);
    if (!lock) {
        return;
    }

    auto* lvgl_theme = static_cast<LvglTheme*>(current_theme_);
    const lv_font_t* text_font =
        (lvgl_theme && lvgl_theme->text_font() && lvgl_theme->text_font()->font())
            ? lvgl_theme->text_font()->font()
            : LV_FONT_DEFAULT;
    const lv_font_t* icon_font =
        (lvgl_theme && lvgl_theme->icon_font() && lvgl_theme->icon_font()->font())
            ? lvgl_theme->icon_font()->font()
            : LV_FONT_DEFAULT;

    lv_obj_t* screen = lv_screen_active();
    if (screen == nullptr) {
        return;
    }
    lv_obj_clean(screen);

#if LEWAY_LANDSCAPE_EYES
    // =========================================================================
    // MODO HORIZONTAL BMO (320x240 DEITADA)
    // Apenas olhos expressivos + boquinha inspirada no BMO sincronizada com a fala
    // Zero barra de topo, zero LeWay, zero Wi-Fi, zero horário, zero texto!
    // =========================================================================
    lv_obj_set_style_bg_color(screen, lv_color_hex(kBgObsidianHex), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_text_font(screen, text_font, 0);
    lv_obj_set_scrollbar_mode(screen, LV_SCROLLBAR_MODE_OFF);

    leway_root_ = lv_obj_create(screen);
    container_ = leway_root_;
    lv_obj_set_size(leway_root_, LV_HOR_RES, LV_VER_RES);
    lv_obj_align(leway_root_, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_bg_color(leway_root_, lv_color_hex(kBgObsidianHex), 0);
    lv_obj_set_style_bg_opa(leway_root_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(leway_root_, 0, 0);
    lv_obj_set_style_radius(leway_root_, 0, 0);
    lv_obj_set_style_pad_all(leway_root_, 0, 0);
    lv_obj_set_scrollbar_mode(leway_root_, LV_SCROLLBAR_MODE_OFF);

    auto make_hidden_label = [this, icon_font]() -> lv_obj_t* {
        lv_obj_t* lbl = lv_label_create(leway_root_);
        lv_label_set_text(lbl, "");
        lv_obj_set_size(lbl, 0, 0);
        lv_obj_set_pos(lbl, -400, -400);
        lv_obj_set_style_text_font(lbl, icon_font, 0);
        lv_obj_set_style_opa(lbl, LV_OPA_TRANSP, 0);
        lv_obj_set_style_text_opa(lbl, LV_OPA_TRANSP, 0);
        lv_obj_add_flag(lbl, LV_OBJ_FLAG_HIDDEN);
        return lbl;
    };
    top_bar_ = nullptr;
    status_label_ = make_hidden_label();
    network_label_ = make_hidden_label();
    mute_label_ = make_hidden_label();
    battery_label_ = make_hidden_label();
    notification_label_ = make_hidden_label();
    chat_message_label_ = make_hidden_label();

    // Bochechinhas quentes sutis (aparecem em riso, carinho e despertar)
    auto make_cheek = [this](int x_offset) -> lv_obj_t* {
        lv_obj_t* c = lv_obj_create(leway_root_);
        lv_obj_set_size(c, 32, 14);
        lv_obj_set_style_radius(c, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(c, lv_color_hex(kBlushWarmHex), 0);
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(c, 0, 0);
        lv_obj_set_style_pad_all(c, 0, 0);
        lv_obj_set_scrollbar_mode(c, LV_SCROLLBAR_MODE_OFF);
        lv_obj_align(c, LV_ALIGN_CENTER, x_offset, 24);
        lv_obj_add_flag(c, LV_OBJ_FLAG_HIDDEN);
        return c;
    };
    cheek_left_ = make_cheek(-104);
    cheek_right_ = make_cheek(104);

    // Dois olhos expressivos bem espaçados (geometria icônica do BMO)
    auto make_bmo_eye = [this](int x_offset, lv_obj_t*& glint_main, lv_obj_t*& glint_sub,
                               lv_obj_t*& lid_top, lv_obj_t*& lid_bot) -> lv_obj_t* {
        lv_obj_t* eye = lv_obj_create(leway_root_);
        lv_obj_set_size(eye, 46, 52);
        lv_obj_set_style_radius(eye, 23, 0);
        lv_obj_set_style_clip_corner(eye, true, 0);
        lv_obj_set_style_bg_color(eye, lv_color_hex(accent_hex_), 0);
        lv_obj_set_style_bg_opa(eye, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(eye, 0, 0);
        lv_obj_set_style_pad_all(eye, 0, 0);
        lv_obj_set_scrollbar_mode(eye, LV_SCROLLBAR_MODE_OFF);
        lv_obj_align(eye, LV_ALIGN_CENTER, x_offset, -28);

        glint_main = lv_obj_create(eye);
        lv_obj_set_size(glint_main, 12, 12);
        lv_obj_set_style_radius(glint_main, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(glint_main, lv_color_hex(kGlintWhiteHex), 0);
        lv_obj_set_style_bg_opa(glint_main, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(glint_main, 0, 0);
        lv_obj_set_scrollbar_mode(glint_main, LV_SCROLLBAR_MODE_OFF);
        lv_obj_align(glint_main, LV_ALIGN_TOP_RIGHT, -9, 9);

        glint_sub = lv_obj_create(eye);
        lv_obj_set_size(glint_sub, 6, 6);
        lv_obj_set_style_radius(glint_sub, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(glint_sub, lv_color_hex(kGlintWhiteHex), 0);
        lv_obj_set_style_bg_opa(glint_sub, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(glint_sub, 0, 0);
        lv_obj_set_scrollbar_mode(glint_sub, LV_SCROLLBAR_MODE_OFF);
        lv_obj_align(glint_sub, LV_ALIGN_BOTTOM_LEFT, 10, -11);

        lid_top = lv_obj_create(eye);
        lv_obj_set_size(lid_top, 64, 0);
        lv_obj_set_style_radius(lid_top, 10, 0);
        lv_obj_set_style_bg_color(lid_top, lv_color_hex(kBgObsidianHex), 0);
        lv_obj_set_style_bg_opa(lid_top, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(lid_top, 0, 0);
        lv_obj_set_scrollbar_mode(lid_top, LV_SCROLLBAR_MODE_OFF);
        lv_obj_align(lid_top, LV_ALIGN_TOP_MID, 0, -6);
        lv_obj_add_flag(lid_top, LV_OBJ_FLAG_HIDDEN);

        lid_bot = lv_obj_create(eye);
        lv_obj_set_size(lid_bot, 66, 0);
        lv_obj_set_style_radius(lid_bot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(lid_bot, lv_color_hex(kBgObsidianHex), 0);
        lv_obj_set_style_bg_opa(lid_bot, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(lid_bot, 0, 0);
        lv_obj_set_scrollbar_mode(lid_bot, LV_SCROLLBAR_MODE_OFF);
        lv_obj_align(lid_bot, LV_ALIGN_BOTTOM_MID, 0, 20);
        lv_obj_add_flag(lid_bot, LV_OBJ_FLAG_HIDDEN);

        return eye;
    };

    eye_left_ = make_bmo_eye(-76, eye_left_glint_main_, eye_left_glint_sub_, lid_top_left_,
                             lid_bot_left_);
    eye_right_ = make_bmo_eye(76, eye_right_glint_main_, eye_right_glint_sub_, lid_top_right_,
                              lid_bot_right_);

    // Boquinha BMO (container com recorte limpo + contorno + interior + lábio superior + linguinha)
    mouth_box_ = lv_obj_create(leway_root_);
    lv_obj_set_size(mouth_box_, 58, 22);
    lv_obj_set_style_bg_opa(mouth_box_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(mouth_box_, 0, 0);
    lv_obj_set_style_pad_all(mouth_box_, 0, 0);
    lv_obj_set_style_radius(mouth_box_, 0, 0);
    lv_obj_set_style_clip_corner(mouth_box_, true, 0);
    lv_obj_set_scrollbar_mode(mouth_box_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_align(mouth_box_, LV_ALIGN_CENTER, 0, 46);

    mouth_shape_ = lv_obj_create(mouth_box_);
    lv_obj_set_size(mouth_shape_, 58, 48);
    lv_obj_set_style_radius(mouth_shape_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(mouth_shape_, lv_color_hex(accent_hex_), 0);
    lv_obj_set_style_bg_opa(mouth_shape_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(mouth_shape_, 0, 0);
    lv_obj_set_style_pad_all(mouth_shape_, 0, 0);
    lv_obj_set_scrollbar_mode(mouth_shape_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_align(mouth_shape_, LV_ALIGN_BOTTOM_MID, 0, 0);

    mouth_inner_ = lv_obj_create(mouth_box_);
    lv_obj_set_size(mouth_inner_, 46, 38);
    lv_obj_set_style_radius(mouth_inner_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_clip_corner(mouth_inner_, true, 0);
    lv_obj_set_style_bg_color(mouth_inner_, lv_color_hex(kBgObsidianHex), 0);
    lv_obj_set_style_bg_opa(mouth_inner_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(mouth_inner_, 0, 0);
    lv_obj_set_style_pad_all(mouth_inner_, 0, 0);
    lv_obj_set_scrollbar_mode(mouth_inner_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_align(mouth_inner_, LV_ALIGN_BOTTOM_MID, 0, -6);

    mouth_tongue_ = lv_obj_create(mouth_inner_);
    lv_obj_set_size(mouth_tongue_, 34, 18);
    lv_obj_set_style_radius(mouth_tongue_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(mouth_tongue_, lv_color_hex(kTongueCoralHex), 0);
    lv_obj_set_style_bg_opa(mouth_tongue_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(mouth_tongue_, 0, 0);
    lv_obj_set_style_pad_all(mouth_tongue_, 0, 0);
    lv_obj_set_scrollbar_mode(mouth_tongue_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_align(mouth_tongue_, LV_ALIGN_BOTTOM_MID, 0, 7);
    lv_obj_add_flag(mouth_tongue_, LV_OBJ_FLAG_HIDDEN);

    mouth_top_lip_ = lv_obj_create(mouth_box_);
    lv_obj_set_size(mouth_top_lip_, 64, 5);
    lv_obj_set_style_radius(mouth_top_lip_, 2, 0);
    lv_obj_set_style_bg_color(mouth_top_lip_, lv_color_hex(accent_hex_), 0);
    lv_obj_set_style_bg_opa(mouth_top_lip_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(mouth_top_lip_, 0, 0);
    lv_obj_set_style_pad_all(mouth_top_lip_, 0, 0);
    lv_obj_set_scrollbar_mode(mouth_top_lip_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_align(mouth_top_lip_, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_add_flag(mouth_top_lip_, LV_OBJ_FLAG_HIDDEN);

    ApplyPresenceTheme("samantha", false);
    wake_anim_ticks_ = 8;
    RenderBmoFace(true);

    anim_timer_ = lv_timer_create(AnimTimerCb, 100, this);
    ESP_LOGI(TAG, "LeWay K10 UI %s iniciada (modo horizontal BMO: olhos + boquinha)", LEWAY_K10_UI_VERSION);
#else
    // =========================================================================
    // MODO VERTICAL RETRATO + AURA (240x320)
    // "LeWay" discreto + Nome da Presença no topo + Retrato circular da Presença
    // dentro dos anéis pulsantes da Aura + "Em espera / Ouvindo / Falando" abaixo
    // Zero legenda, zero caixa de texto, zero sobreposição!
    // =========================================================================
    lv_obj_set_style_bg_color(screen, lv_color_hex(kBgFreijoHex), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_text_font(screen, text_font, 0);
    lv_obj_set_style_text_color(screen, lv_color_hex(kTextCreamHex), 0);
    lv_obj_set_scrollbar_mode(screen, LV_SCROLLBAR_MODE_OFF);

    leway_root_ = lv_obj_create(screen);
    container_ = leway_root_;
    lv_obj_set_size(leway_root_, LV_HOR_RES, LV_VER_RES);
    lv_obj_align(leway_root_, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_bg_color(leway_root_, lv_color_hex(kBgFreijoHex), 0);
    lv_obj_set_style_bg_opa(leway_root_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(leway_root_, 0, 0);
    lv_obj_set_style_radius(leway_root_, 0, 0);
    lv_obj_set_style_pad_all(leway_root_, 0, 0);
    lv_obj_set_scrollbar_mode(leway_root_, LV_SCROLLBAR_MODE_OFF);

    auto make_hidden_label = [this, icon_font]() -> lv_obj_t* {
        lv_obj_t* lbl = lv_label_create(leway_root_);
        lv_label_set_text(lbl, "");
        lv_obj_set_size(lbl, 0, 0);
        lv_obj_set_pos(lbl, -400, -400);
        lv_obj_set_style_text_font(lbl, icon_font, 0);
        lv_obj_set_style_opa(lbl, LV_OPA_TRANSP, 0);
        lv_obj_set_style_text_opa(lbl, LV_OPA_TRANSP, 0);
        lv_obj_add_flag(lbl, LV_OBJ_FLAG_HIDDEN);
        return lbl;
    };

    // Topo limpo: "LeWay" discreto + Nome da Presença ativa + Wi-Fi no canto direito
    top_bar_ = nullptr;
    header_brand_label_ = lv_label_create(leway_root_);
    lv_label_set_text(header_brand_label_, "LeWay");
    lv_obj_set_style_text_color(header_brand_label_, lv_color_hex(kTextMutedHex), 0);
    lv_obj_set_style_text_opa(header_brand_label_, LV_OPA_80, 0);
    lv_obj_set_style_text_letter_space(header_brand_label_, 2, 0);
    lv_obj_align(header_brand_label_, LV_ALIGN_TOP_MID, 0, 8);

    presence_name_label_ = lv_label_create(leway_root_);
    lv_obj_set_width(presence_name_label_, LV_HOR_RES - 28);
    lv_obj_set_style_text_align(presence_name_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(presence_name_label_, lv_color_hex(kTextCreamHex), 0);
    lv_obj_set_style_text_letter_space(presence_name_label_, 1, 0);
    lv_label_set_long_mode(presence_name_label_, LV_LABEL_LONG_DOT);
    lv_label_set_text(presence_name_label_, "Samantha");
    lv_obj_align(presence_name_label_, LV_ALIGN_TOP_MID, 0, 28);

    // Status da classe base fica 100% fora da tela e invisível para nunca sobrepor o topo
    status_label_ = make_hidden_label();

    network_label_ = lv_label_create(leway_root_);
    lv_label_set_text(network_label_, "");
    lv_obj_set_style_text_font(network_label_, icon_font, 0);
    lv_obj_set_style_text_color(network_label_, lv_color_hex(kTextMutedHex), 0);
    lv_obj_set_style_text_opa(network_label_, LV_OPA_70, 0);
    lv_obj_align(network_label_, LV_ALIGN_TOP_RIGHT, -12, 8);

    notification_label_ = lv_label_create(leway_root_);
    lv_label_set_text(notification_label_, "");
    lv_obj_set_width(notification_label_, LV_HOR_RES - 36);
    lv_obj_set_style_text_align(notification_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_color(notification_label_, lv_color_hex(kCardDarkHex), 0);
    lv_obj_set_style_bg_opa(notification_label_, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(notification_label_, lv_color_hex(kTextCreamHex), 0);
    lv_obj_set_style_pad_hor(notification_label_, 8, 0);
    lv_obj_set_style_pad_ver(notification_label_, 4, 0);
    lv_obj_set_style_radius(notification_label_, 8, 0);
    lv_obj_align(notification_label_, LV_ALIGN_TOP_MID, 0, 52);
    lv_obj_add_flag(notification_label_, LV_OBJ_FLAG_HIDDEN);

    mute_label_ = make_hidden_label();
    battery_label_ = make_hidden_label();
    chat_message_label_ = make_hidden_label();

    // Palco central XL (220x220): 2 anéis da Aura pulsando ao redor do retrato circular 136x136
    aura_stage_ = lv_obj_create(leway_root_);
    lv_obj_set_size(aura_stage_, 220, 220);
    lv_obj_align(aura_stage_, LV_ALIGN_CENTER, 0, 6);
    lv_obj_set_style_bg_color(aura_stage_, lv_color_hex(kBgFreijoHex), 0);
    lv_obj_set_style_bg_opa(aura_stage_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(aura_stage_, 0, 0);
    lv_obj_set_style_pad_all(aura_stage_, 0, 0);
    lv_obj_set_scrollbar_mode(aura_stage_, LV_SCROLLBAR_MODE_OFF);

    aura_outer_ = lv_obj_create(aura_stage_);
    lv_obj_set_size(aura_outer_, last_outer_d_, last_outer_d_);
    lv_obj_center(aura_outer_);
    lv_obj_set_style_radius(aura_outer_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(aura_outer_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(aura_outer_, 0, 0);
    lv_obj_set_scrollbar_mode(aura_outer_, LV_SCROLLBAR_MODE_OFF);

    aura_mid_ = lv_obj_create(aura_stage_);
    lv_obj_set_size(aura_mid_, last_mid_d_, last_mid_d_);
    lv_obj_center(aura_mid_);
    lv_obj_set_style_radius(aura_mid_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(aura_mid_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(aura_mid_, 0, 0);
    lv_obj_set_scrollbar_mode(aura_mid_, LV_SCROLLBAR_MODE_OFF);

    // Moldura circular fixa (142x142) com borda luminosa e recorte redondo para o retrato 136x136
    aura_core_ = lv_obj_create(aura_stage_);
    lv_obj_set_size(aura_core_, last_core_d_, last_core_d_);
    lv_obj_center(aura_core_);
    lv_obj_set_style_radius(aura_core_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_clip_corner(aura_core_, true, 0);
    lv_obj_set_style_bg_color(aura_core_, lv_color_hex(kCardDarkHex), 0);
    lv_obj_set_style_bg_opa(aura_core_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(aura_core_, 3, 0);
    lv_obj_set_style_border_color(aura_core_, lv_color_hex(accent_hex_), 0);
    lv_obj_set_style_border_opa(aura_core_, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(aura_core_, 0, 0);
    lv_obj_set_scrollbar_mode(aura_core_, LV_SCROLLBAR_MODE_OFF);

    portrait_img_ = lv_image_create(aura_core_);
    lv_obj_set_size(portrait_img_, kLewayPortraitSize, kLewayPortraitSize);
    lv_obj_center(portrait_img_);
    lv_obj_set_style_radius(portrait_img_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_clip_corner(portrait_img_, true, 0);

    // Estado único e direto na base ("Em espera", "Ouvindo", "Pensando", "Falando")
    state_word_label_ = lv_label_create(leway_root_);
    lv_obj_set_width(state_word_label_, LV_HOR_RES - 20);
    lv_obj_set_style_text_align(state_word_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_letter_space(state_word_label_, 1, 0);
    lv_obj_set_style_text_color(state_word_label_, lv_color_hex(kTextMutedHex), 0);
    lv_label_set_text(state_word_label_, "Em espera");
    lv_obj_align(state_word_label_, LV_ALIGN_BOTTOM_MID, 0, -14);

    ApplyPresenceTheme("samantha", false);
    UpdateStateWordLabel(true);
    anim_timer_ = lv_timer_create(AnimTimerCb, 200, this);
    ESP_LOGI(TAG, "LeWay K10 UI %s iniciada (modo vertical: LeWay + Nome + Retrato na Aura pulsante)", LEWAY_K10_UI_VERSION);
#endif
}

const char* LewayK10Display::PickSingleStateWord() const {
    switch (voice_state_) {
        case VoiceState::Connecting:
            return "Conectando";
        case VoiceState::Listening:
            return "Ouvindo";
        case VoiceState::Thinking:
            return "Pensando";
        case VoiceState::Speaking:
            return "Falando";
        case VoiceState::Idle:
        default:
            return "Em espera";
    }
}

void LewayK10Display::UpdateStateWordLabel(bool force) {
#if LEWAY_LANDSCAPE_EYES
    (void)force;
    return;
#else
    if (!state_word_label_) return;

    const char* next_word = PickSingleStateWord();
    if (force || active_state_word_ != next_word) {
        active_state_word_ = next_word;
        lv_label_set_text(state_word_label_, next_word);
    }

    uint32_t color_hex = kTextMutedHex;
    if (voice_state_ == VoiceState::Speaking || voice_state_ == VoiceState::Listening ||
        voice_state_ == VoiceState::Thinking) {
        color_hex = accent_hex_;
    }
    lv_obj_set_style_text_color(state_word_label_, lv_color_hex(color_hex), 0);
#endif
}

void LewayK10Display::SetStatus(const char* status) {
    if (!setup_ui_called_ || status == nullptr) return;
    DisplayLockGuard lock(this);
    if (!lock) return;

    VoiceState prev_state = voice_state_;
    std::string st(status);

    bool is_error = (st.find("Error") != std::string::npos ||
                     st.find("Fail") != std::string::npos ||
                     st.find("Offline") != std::string::npos ||
                     st.find("Disconnect") != std::string::npos ||
                     st.find("Erro") != std::string::npos ||
                     st.find("错误") != std::string::npos ||
                     st.find("失败") != std::string::npos);

    if (st.find("Speaking") != std::string::npos || st.find("说话") != std::string::npos ||
        st.find("Falando") != std::string::npos) {
        voice_state_ = VoiceState::Speaking;
        idle_ticks_ = 0;
        if (current_mood_ == VisualMood::Sleepy || current_mood_ == VisualMood::Grumpy) {
            current_mood_ = VisualMood::Happy;
        }
    } else if (st.find("Listening") != std::string::npos || st.find("聆听") != std::string::npos ||
               st.find("Ouvindo") != std::string::npos || st.find("Escutando") != std::string::npos) {
        voice_state_ = VoiceState::Listening;
        idle_ticks_ = 0;
        if (prev_state == VoiceState::Idle || prev_state == VoiceState::Connecting) {
            wake_anim_ticks_ = 10;
            current_mood_ = VisualMood::Happy;
            target_gaze_x_ = 0;
            target_gaze_y_ = -4;
        }
    } else if (st.find("Connecting") != std::string::npos || st.find("连接") != std::string::npos ||
               st.find("Conectando") != std::string::npos) {
        voice_state_ = VoiceState::Connecting;
        idle_ticks_ = 0;
    } else {
        voice_state_ = VoiceState::Idle;
        if (is_error) {
            current_mood_ = VisualMood::Grumpy;
            error_shake_ticks_ = 12;
        } else if (prev_state != VoiceState::Idle && current_mood_ == VisualMood::Grumpy) {
            current_mood_ = VisualMood::Neutral;
        }
    }

#if LEWAY_LANDSCAPE_EYES
    RenderBmoFace(false);
#else
    if (notification_label_ != nullptr) {
        lv_obj_add_flag(notification_label_, LV_OBJ_FLAG_HIDDEN);
    }
    if (status_label_ != nullptr) {
        lv_label_set_text(status_label_, "");
        lv_obj_add_flag(status_label_, LV_OBJ_FLAG_HIDDEN);
    }
    UpdateStateWordLabel(true);
#endif
    last_status_update_time_ = std::chrono::system_clock::now();
}

void LewayK10Display::ShowNotification(const std::string& notification, int duration_ms) {
    ShowNotification(notification.c_str(), duration_ms);
}

void LewayK10Display::ShowNotification(const char* notification, int duration_ms) {
#if LEWAY_LANDSCAPE_EYES
    (void)notification;
    (void)duration_ms;
    return;
#else
    if (!setup_ui_called_ || notification == nullptr || notification[0] == '\0') {
        return;
    }
    DisplayLockGuard lock(this);
    if (!lock || notification_label_ == nullptr) {
        return;
    }
    lv_label_set_text(notification_label_, notification);
    lv_obj_remove_flag(notification_label_, LV_OBJ_FLAG_HIDDEN);
    if (status_label_ != nullptr) {
        lv_label_set_text(status_label_, "");
        lv_obj_add_flag(status_label_, LV_OBJ_FLAG_HIDDEN);
    }
    if (notification_timer_ != nullptr) {
        esp_timer_stop(notification_timer_);
        esp_timer_start_once(notification_timer_, static_cast<uint64_t>(duration_ms) * 1000ULL);
    }
#endif
}

bool LewayK10Display::SetEmotion(const char* emotion) {
    if (!setup_ui_called_ || emotion == nullptr) return false;
    DisplayLockGuard lock(this);
    if (!lock) return false;

    std::string emo(emotion);

    // Protocolo LeWay: "presence:<id>" troca paleta/cor e LEDs RGB
    constexpr const char* kPresencePrefix = "presence:";
    if (emo.rfind(kPresencePrefix, 0) == 0) {
        ApplyPresenceTheme(emo.substr(std::strlen(kPresencePrefix)), true);
        wake_anim_ticks_ = 8;
        return true;
    }

    // Protocolo LeWay Abajur: "lamp:RRGGBB" trava cor fixa | "lamp:off" volta ao automático
    constexpr const char* kLampPrefix = "lamp:";
    if (emo.rfind(kLampPrefix, 0) == 0) {
        std::string val = emo.substr(std::strlen(kLampPrefix));
        if (val == "off" || val == "auto") {
            if (lamp_cb_) {
                lamp_cb_(false, 0, 0, 0);
            }
            return true;
        }
        if (val.size() == 6) {
            char* endptr = nullptr;
            unsigned long rgb = std::strtoul(val.c_str(), &endptr, 16);
            if (endptr != nullptr && *endptr == '\0') {
                uint8_t r = static_cast<uint8_t>((rgb >> 16) & 0xFF);
                uint8_t g = static_cast<uint8_t>((rgb >> 8) & 0xFF);
                uint8_t b = static_cast<uint8_t>(rgb & 0xFF);
                if (lamp_cb_) {
                    lamp_cb_(true, r, g, b);
                } else if (rgb_cb_) {
                    rgb_cb_(r, g, b);
                }
                return true;
            }
        }
        return true;
    }

    idle_ticks_ = 0;

    if (emo == "laughing" || emo == "funny" || emo == "silly") {
        current_mood_ = VisualMood::Laughing;
    } else if (emo == "happy" || emo == "cool" || emo == "confident" || emo == "winking") {
        current_mood_ = VisualMood::Happy;
    } else if (emo == "questioning" || emo == "curious") {
        current_mood_ = VisualMood::Questioning;
        target_gaze_x_ = 16;
        target_gaze_y_ = -8;
    } else if (emo == "thinking" || emo == "confused") {
        current_mood_ = VisualMood::Thinking;
        target_gaze_x_ = 18;
        target_gaze_y_ = -10;
        if (voice_state_ == VoiceState::Listening) {
            voice_state_ = VoiceState::Thinking;
        }
    } else if (emo == "surprised" || emo == "shocked") {
        current_mood_ = VisualMood::Surprised;
        target_gaze_x_ = 0;
        target_gaze_y_ = -4;
    } else if (emo == "sad" || emo == "crying") {
        current_mood_ = VisualMood::Sad;
        target_gaze_x_ = 0;
        target_gaze_y_ = 8;
    } else if (emo == "loving" || emo == "kissy") {
        current_mood_ = VisualMood::Loving;
        target_gaze_x_ = 0;
        target_gaze_y_ = -2;
    } else if (emo == "observing" || emo == "looking" || emo == "camera") {
        current_mood_ = VisualMood::Observing;
        target_gaze_x_ = 0;
        target_gaze_y_ = -4;
    } else if (emo == "measuring" || emo == "sensors") {
        current_mood_ = VisualMood::Measuring;
        target_gaze_x_ = -14;
        target_gaze_y_ = -4;
    } else if (emo == "sleepy" || emo == "relaxed") {
        current_mood_ = VisualMood::Sleepy;
    } else if (emo == "angry" || emo == "grumpy" || emo == "error") {
        current_mood_ = VisualMood::Grumpy;
        error_shake_ticks_ = 10;
    } else {
        current_mood_ = VisualMood::Neutral;
    }

#if LEWAY_LANDSCAPE_EYES
    RenderBmoFace(false);
#else
    ApplyPortraitMoodGeometry(blink_phase_ > 0);
    UpdateStateWordLabel(false);
#endif
    return true;
}

void LewayK10Display::SetChatMessage(const char* role, const char* content) {
    // Zero legendas na tela! Mantemos tudo limpo e sem texto de conversa.
    (void)role;
    (void)content;
}

void LewayK10Display::RemoveChatMessage(const char* /*role*/, const char* /*content*/) {}

void LewayK10Display::ClearChatMessages() {}

void LewayK10Display::SetPreviewImage(std::unique_ptr<LvglImage> /*image*/) {}

void LewayK10Display::SetHideSubtitle(bool hide) {
    hide_subtitle_ = hide;
}

void LewayK10Display::SetTheme(Theme* theme) {
    if (theme == nullptr) return;
    DisplayLockGuard lock(this);
    if (!lock) return;

    current_theme_ = theme;
    auto* lvgl_theme = static_cast<LvglTheme*>(theme);

    const lv_font_t* text_font =
        (lvgl_theme->text_font() && lvgl_theme->text_font()->font())
            ? lvgl_theme->text_font()->font()
            : nullptr;
    const lv_font_t* icon_font =
        (lvgl_theme->icon_font() && lvgl_theme->icon_font()->font())
            ? lvgl_theme->icon_font()->font()
            : nullptr;

    lv_obj_t* screen = lv_screen_active();
    if (text_font != nullptr && screen != nullptr) {
        lv_obj_set_style_text_font(screen, text_font, 0);
    }
    if (icon_font != nullptr) {
        if (network_label_) lv_obj_set_style_text_font(network_label_, icon_font, 0);
    }
}

void LewayK10Display::ApplyPresenceTheme(const std::string& presence_id, bool update_leds) {
    static const PresenceTheme kThemes[] = {
        {"dora", "Dora", 0x3D3929, 0x5A6144, 0x99B87E, 30, 50, 22},
        {"ze_baiano", "Zé Baiano", 0x4E341E, 0x875628, 0xF0A64A, 65, 38, 8},
        {"jorge", "Jorge Carioca", 0x263832, 0x295E56, 0x38C2B4, 10, 52, 48},
        {"papai_noel", "Papai Noel", 0x492B20, 0x7E4230, 0xE2795A, 68, 22, 14},
        {"saci", "Saci", 0x4D2A1C, 0x8B3E24, 0xEE6D44, 70, 20, 8},
        {"emilia", "Emília", 0x4C2B31, 0x884457, 0xEE7AA0, 65, 18, 36},
        {"lyra", "Lyra", 0x4A2B30, 0x82444F, 0xDC7A8E, 68, 22, 34},
        {"samantha", "Samantha", 0x4F3821, 0x8D5F2C, 0xF2B15C, 72, 46, 12},
        {"lua", "Lua", 0x26214A, 0x5B4B9E, 0xB8A6FF, 44, 34, 78},
        {"bia_banca", "Bia da Banca", 0x1E354A, 0x2F668A, 0x5CB3E0, 22, 54, 72},
        {"bento_cangaco", "Seu Bento", 0x452A1B, 0x7A4728, 0xD48248, 66, 36, 14},
        {"heitor", "Heitor", 0x3D1D20, 0x722D32, 0xD65C60, 68, 22, 24},
    };

    const PresenceTheme* selected = &kThemes[7];  // Samantha warm amber default
    for (const auto& t : kThemes) {
        if (presence_id == t.id) {
            selected = &t;
            break;
        }
    }

    accent_hex_ = selected->core_hex;
    lv_color_t core_c = lv_color_hex(selected->core_hex);

#if LEWAY_LANDSCAPE_EYES
    if (eye_left_) lv_obj_set_style_bg_color(eye_left_, core_c, 0);
    if (eye_right_) lv_obj_set_style_bg_color(eye_right_, core_c, 0);
    if (mouth_shape_) lv_obj_set_style_bg_color(mouth_shape_, core_c, 0);
    if (mouth_top_lip_) lv_obj_set_style_bg_color(mouth_top_lip_, core_c, 0);
#else
    lv_color_t outer_c = lv_color_hex(selected->outer_hex);
    lv_color_t mid_c = lv_color_hex(selected->mid_hex);
    if (header_brand_label_) lv_obj_set_style_text_color(header_brand_label_, core_c, 0);
    if (presence_name_label_) {
        lv_label_set_text(presence_name_label_, selected->display_name);
        lv_obj_set_style_text_color(presence_name_label_, lv_color_hex(kTextCreamHex), 0);
    }
    if (aura_outer_) lv_obj_set_style_bg_color(aura_outer_, outer_c, 0);
    if (aura_mid_) lv_obj_set_style_bg_color(aura_mid_, mid_c, 0);
    if (aura_core_) {
        lv_obj_set_style_bg_color(aura_core_, lv_color_hex(kCardDarkHex), 0);
        lv_obj_set_style_border_color(aura_core_, core_c, 0);
    }
    if (portrait_img_) {
        active_portrait_dsc_ = {};
        active_portrait_dsc_.header.magic = LV_IMAGE_HEADER_MAGIC;
        active_portrait_dsc_.header.cf = LV_COLOR_FORMAT_RGB565;
        active_portrait_dsc_.header.flags = 0;
        active_portrait_dsc_.header.w = kLewayPortraitSize;
        active_portrait_dsc_.header.h = kLewayPortraitSize;
        active_portrait_dsc_.header.stride = kLewayPortraitSize * 2;
        active_portrait_dsc_.data_size = kLewayPortraitBytes;
        active_portrait_dsc_.data = GetLewayPortraitPixels(selected->id);
        lv_image_set_src(portrait_img_, &active_portrait_dsc_);
        lv_obj_invalidate(portrait_img_);
    }
    UpdateStateWordLabel(false);
#endif

    if (update_leds && rgb_cb_) {
        rgb_cb_(selected->led_r, selected->led_g, selected->led_b);
    }
    ESP_LOGI(TAG, "Tema LeWay aplicado: %s (#%06lX)", selected->display_name,
             static_cast<unsigned long>(accent_hex_));
}

void LewayK10Display::RenderBmoMouth(MouthMode mode, int w, int h, int x, int y,
                                     bool tongue_vis, bool force) {
#if LEWAY_LANDSCAPE_EYES
    if (!mouth_box_ || !mouth_shape_ || !mouth_inner_ || !mouth_top_lip_ || !mouth_tongue_) {
        return;
    }

    int mode_i = static_cast<int>(mode);
    bool geom_changed = force || (mode_i != face_cache_.mouth_mode) || (w != face_cache_.mw) ||
                        (h != face_cache_.mh) || (tongue_vis != face_cache_.tongue_vis);
    bool pos_changed = force || (x != face_cache_.mx) || (y != face_cache_.my);

    if (pos_changed) {
        face_cache_.mx = x;
        face_cache_.my = y;
        lv_obj_align(mouth_box_, LV_ALIGN_CENTER, x, y);
    }

    if (!geom_changed) {
        return;
    }

    face_cache_.mouth_mode = mode_i;
    face_cache_.mw = w;
    face_cache_.mh = h;
    face_cache_.tongue_vis = tongue_vis;

    lv_obj_set_size(mouth_box_, w, h);

    switch (mode) {
        case MouthMode::OpenD: {
            // Boquinha aberta em "D" deitado estilo BMO com lábio reto e linguinha coral
            lv_obj_set_style_radius(mouth_box_, 6, 0);
            int circle_h = (h * 2 > w) ? (h * 2) : w;
            lv_obj_set_size(mouth_shape_, w, circle_h);
            lv_obj_set_style_radius(mouth_shape_, LV_RADIUS_CIRCLE, 0);
            lv_obj_align(mouth_shape_, LV_ALIGN_BOTTOM_MID, 0, 0);

            int in_w = (w > 12) ? (w - 10) : 6;
            int in_h = (circle_h > 12) ? (circle_h - 10) : 6;
            lv_obj_remove_flag(mouth_inner_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_size(mouth_inner_, in_w, in_h);
            lv_obj_set_style_radius(mouth_inner_, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(mouth_inner_, lv_color_hex(kMouthInnerHex), 0);
            lv_obj_align(mouth_inner_, LV_ALIGN_BOTTOM_MID, 0, -5);

            lv_obj_remove_flag(mouth_top_lip_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_size(mouth_top_lip_, w, 5);
            lv_obj_align(mouth_top_lip_, LV_ALIGN_TOP_MID, 0, 0);

            if (tongue_vis && h >= 22) {
                int tw = (in_w * 7) / 10;
                int th = (h * 5) / 10;
                if (tw < 14) tw = 14;
                if (th < 10) th = 10;
                lv_obj_set_size(mouth_tongue_, tw, th);
                lv_obj_align(mouth_tongue_, LV_ALIGN_BOTTOM_MID, 0, th / 3);
                lv_obj_remove_flag(mouth_tongue_, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(mouth_tongue_, LV_OBJ_FLAG_HIDDEN);
            }
            break;
        }
        case MouthMode::OpenO: {
            // Boquinha redonda em "O" (surpreso, observando, cochilando ou vogal redonda)
            lv_obj_set_style_radius(mouth_box_, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_size(mouth_shape_, w, h);
            lv_obj_set_style_radius(mouth_shape_, LV_RADIUS_CIRCLE, 0);
            lv_obj_align(mouth_shape_, LV_ALIGN_CENTER, 0, 0);

            int in_w = (w > 12) ? (w - 10) : 6;
            int in_h = (h > 12) ? (h - 10) : 6;
            lv_obj_remove_flag(mouth_inner_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_size(mouth_inner_, in_w, in_h);
            lv_obj_set_style_radius(mouth_inner_, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(mouth_inner_, lv_color_hex(kMouthInnerHex), 0);
            lv_obj_align(mouth_inner_, LV_ALIGN_CENTER, 0, 0);

            lv_obj_add_flag(mouth_top_lip_, LV_OBJ_FLAG_HIDDEN);
            if (tongue_vis && h >= 26) {
                lv_obj_set_size(mouth_tongue_, in_w - 2, 10);
                lv_obj_align(mouth_tongue_, LV_ALIGN_BOTTOM_MID, 0, 4);
                lv_obj_remove_flag(mouth_tongue_, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(mouth_tongue_, LV_OBJ_FLAG_HIDDEN);
            }
            break;
        }
        case MouthMode::FlatSide: {
            // Tracinho lateral simpático (pensando / curioso)
            lv_obj_set_style_radius(mouth_box_, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_size(mouth_shape_, w, h);
            lv_obj_set_style_radius(mouth_shape_, LV_RADIUS_CIRCLE, 0);
            lv_obj_align(mouth_shape_, LV_ALIGN_CENTER, 0, 0);

            lv_obj_add_flag(mouth_inner_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(mouth_top_lip_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(mouth_tongue_, LV_OBJ_FLAG_HIDDEN);
            break;
        }
        case MouthMode::SadArc: {
            // Arco invertido tristinho (◠)
            lv_obj_set_style_radius(mouth_box_, 0, 0);
            int circle_h = h * 2 + 6;
            lv_obj_set_size(mouth_shape_, w, circle_h);
            lv_obj_set_style_radius(mouth_shape_, LV_RADIUS_CIRCLE, 0);
            lv_obj_align(mouth_shape_, LV_ALIGN_TOP_MID, 0, 0);

            int in_w = (w > 12) ? (w - 12) : 6;
            int in_h = (circle_h > 12) ? (circle_h - 10) : 6;
            lv_obj_remove_flag(mouth_inner_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_size(mouth_inner_, in_w, in_h);
            lv_obj_set_style_radius(mouth_inner_, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(mouth_inner_, lv_color_hex(kBgObsidianHex), 0);
            lv_obj_align(mouth_inner_, LV_ALIGN_TOP_MID, 0, 6);

            lv_obj_add_flag(mouth_top_lip_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(mouth_tongue_, LV_OBJ_FLAG_HIDDEN);
            break;
        }
        case MouthMode::SmileArc:
        default: {
            // Sorrisinho clássico em arco "U" (◡) do BMO
            lv_obj_set_style_radius(mouth_box_, 0, 0);
            int circle_h = h * 2 + 6;
            lv_obj_set_size(mouth_shape_, w, circle_h);
            lv_obj_set_style_radius(mouth_shape_, LV_RADIUS_CIRCLE, 0);
            lv_obj_align(mouth_shape_, LV_ALIGN_BOTTOM_MID, 0, 0);

            int in_w = (w > 12) ? (w - 12) : 6;
            int in_h = (circle_h > 12) ? (circle_h - 10) : 6;
            lv_obj_remove_flag(mouth_inner_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_size(mouth_inner_, in_w, in_h);
            lv_obj_set_style_radius(mouth_inner_, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(mouth_inner_, lv_color_hex(kBgObsidianHex), 0);
            lv_obj_align(mouth_inner_, LV_ALIGN_BOTTOM_MID, 0, -6);

            lv_obj_add_flag(mouth_top_lip_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(mouth_tongue_, LV_OBJ_FLAG_HIDDEN);
            break;
        }
    }
#else
    (void)mode;
    (void)w;
    (void)h;
    (void)x;
    (void)y;
    (void)tongue_vis;
    (void)force;
#endif
}

void LewayK10Display::RenderBmoFace(bool force) {
#if LEWAY_LANDSCAPE_EYES
    if (!eye_left_ || !eye_right_) return;

    VisualMood effective_mood = current_mood_;
    if (voice_state_ == VoiceState::Idle && wake_anim_ticks_ == 0 && error_shake_ticks_ == 0 &&
        current_mood_ != VisualMood::Grumpy) {
        if (idle_ticks_ > 850) {
            effective_mood = VisualMood::Sleepy;
        } else if (idle_ticks_ > 350) {
            effective_mood = VisualMood::Neutral;
        }
    }

    int bounce_y = 0;
    if (wake_anim_ticks_ > 0) {
        static constexpr int kWakeBounce[10] = {0, -3, -8, -11, -8, -3, -6, -3, 0, 0};
        int idx = 10 - wake_anim_ticks_;
        if (idx >= 0 && idx < 10) bounce_y = kWakeBounce[idx];
    }

    int shake_x = 0;
    if (error_shake_ticks_ > 0) {
        static constexpr int kShake[12] = {-10, 10, -8, 8, -6, 6, -4, 4, -2, 2, 0, 0};
        int idx = 12 - error_shake_ticks_;
        if (idx >= 0 && idx < 12) shake_x = kShake[idx];
    }

    int speak_eye_h = 0;
    int speak_eye_y = 0;
    if (voice_state_ == VoiceState::Speaking) {
        static constexpr int kSpeakWave[8] = {0, 4, 7, 4, 1, 6, 3, 0};
        speak_eye_h = kSpeakWave[anim_tick_ % 8];
        speak_eye_y = -(speak_eye_h / 2);
    } else if (voice_state_ == VoiceState::Listening || voice_state_ == VoiceState::Thinking) {
        static constexpr int kListenWave[6] = {0, 2, 4, 3, 1, 0};
        speak_eye_h = kListenWave[(anim_tick_ >> 1) % 6];
    }

    bool blinking_now = (blink_phase_ == 1 || blink_phase_ == 3);

    int lw = 46, lh = 52, lrad = 23;
    int rw = 46, rh = 52, rrad = 23;
    int l_top_h = 0, r_top_h = 0;
    int l_bot_h = 0, r_bot_h = 0;
    int mood_y = -28;
    bool glint_vis = true;
    int glint_big = 12;
    bool cheeks_vis = false;

    if (blinking_now) {
        lw = rw = 50;
        lh = rh = 7;
        lrad = rrad = 4;
        mood_y = -22;
        glint_vis = false;
        cheeks_vis = (effective_mood == VisualMood::Loving ||
                      effective_mood == VisualMood::Laughing || wake_anim_ticks_ > 0);
    } else if (wake_anim_ticks_ > 2) {
        lw = rw = 50;
        lh = rh = 50;
        lrad = rrad = 25;
        l_bot_h = r_bot_h = 30;
        mood_y = -32;
        glint_big = 14;
        cheeks_vis = true;
    } else {
        switch (effective_mood) {
            case VisualMood::Loving:
                lw = rw = 50;
                lh = rh = 52 + (speak_eye_h / 2);
                lrad = rrad = 25;
                l_bot_h = r_bot_h = 30;
                mood_y = -30;
                glint_big = 14;
                cheeks_vis = true;
                break;
            case VisualMood::Laughing:
                lw = rw = 52;
                lh = rh = 48;
                lrad = rrad = 26;
                l_bot_h = r_bot_h = 34;
                mood_y = -32 + ((anim_tick_ & 1U) ? -2 : 1);
                glint_vis = false;
                cheeks_vis = true;
                break;
            case VisualMood::Happy:
                lw = rw = 48;
                lh = rh = 52 + speak_eye_h;
                lrad = rrad = 24;
                l_bot_h = r_bot_h = (voice_state_ == VoiceState::Speaking) ? 20 : 14;
                mood_y = -29;
                glint_big = 13;
                cheeks_vis = (voice_state_ == VoiceState::Speaking);
                break;
            case VisualMood::Observing:
            case VisualMood::Surprised:
                lw = rw = 54;
                lh = rh = 62 + (speak_eye_h / 2);
                lrad = rrad = 27;
                mood_y = -32;
                glint_big = 16;
                break;
            case VisualMood::Measuring:
            case VisualMood::Thinking:
            case VisualMood::Questioning:
                lw = 44; lh = 52 + (speak_eye_h / 2); lrad = 22; l_top_h = 0;
                rw = 44; rh = 46;                      rrad = 22; r_top_h = 18;
                mood_y = -28;
                glint_big = 11;
                break;
            case VisualMood::Sad:
                lw = rw = 44;
                lh = rh = 46;
                lrad = rrad = 22;
                l_top_h = r_top_h = 16;
                mood_y = -18;
                glint_big = 10;
                break;
            case VisualMood::Grumpy:
                lw = rw = 48;
                lh = rh = 44;
                lrad = rrad = 18;
                l_top_h = r_top_h = 20;
                mood_y = -22;
                glint_big = 9;
                break;
            case VisualMood::Sleepy:
                lw = rw = 48;
                lh = rh = (idle_ticks_ > 1050) ? 14 : 30;
                lrad = rrad = (idle_ticks_ > 1050) ? 7 : 15;
                l_top_h = r_top_h = (idle_ticks_ > 1050) ? 0 : 14;
                mood_y = -18 + (((anim_tick_ >> 3) & 1U) ? 2 : 0);
                glint_vis = (idle_ticks_ <= 1050);
                glint_big = 8;
                break;
            case VisualMood::Neutral:
            default:
                lw = rw = 46;
                lh = rh = 52 + speak_eye_h;
                lrad = rrad = 23;
                l_top_h = r_top_h = (voice_state_ == VoiceState::Idle && idle_ticks_ > 350) ? 10 : 0;
                mood_y = -28;
                glint_big = 12;
                break;
        }
    }

    int lx = -76 + gaze_x_ + shake_x;
    int rx = 76 + gaze_x_ + shake_x;
    int ly = mood_y + gaze_y_ + bounce_y + speak_eye_y;
    int ry = mood_y + gaze_y_ + bounce_y + speak_eye_y;

    if (force || lw != face_cache_.lw || lh != face_cache_.lh) {
        lv_obj_set_size(eye_left_, lw, lh);
        face_cache_.lw = lw;
        face_cache_.lh = lh;
    }
    if (force || rw != face_cache_.rw || rh != face_cache_.rh) {
        lv_obj_set_size(eye_right_, rw, rh);
        face_cache_.rw = rw;
        face_cache_.rh = rh;
    }
    if (force || lrad != face_cache_.lrad) {
        lv_obj_set_style_radius(eye_left_, lrad, 0);
        face_cache_.lrad = lrad;
    }
    if (force || rrad != face_cache_.rrad) {
        lv_obj_set_style_radius(eye_right_, rrad, 0);
        face_cache_.rrad = rrad;
    }
    if (force || lx != face_cache_.lx || ly != face_cache_.ly) {
        lv_obj_align(eye_left_, LV_ALIGN_CENTER, lx, ly);
        face_cache_.lx = lx;
        face_cache_.ly = ly;
    }
    if (force || rx != face_cache_.rx || ry != face_cache_.ry) {
        lv_obj_align(eye_right_, LV_ALIGN_CENTER, rx, ry);
        face_cache_.rx = rx;
        face_cache_.ry = ry;
    }

    auto apply_top_lid = [](lv_obj_t* lid, int h, int& cached_h, bool f) {
        if (!lid || (!f && h == cached_h)) return;
        cached_h = h;
        if (h <= 0) {
            lv_obj_add_flag(lid, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_set_size(lid, 64, h + 6);
            lv_obj_align(lid, LV_ALIGN_TOP_MID, 0, -6);
            lv_obj_remove_flag(lid, LV_OBJ_FLAG_HIDDEN);
        }
    };
    apply_top_lid(lid_top_left_, l_top_h, face_cache_.l_top_h, force);
    apply_top_lid(lid_top_right_, r_top_h, face_cache_.r_top_h, force);

    auto apply_bot_lid = [](lv_obj_t* lid, int h, int& cached_h, bool f) {
        if (!lid || (!f && h == cached_h)) return;
        cached_h = h;
        if (h <= 0) {
            lv_obj_add_flag(lid, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_set_size(lid, 68, h + 20);
            lv_obj_align(lid, LV_ALIGN_BOTTOM_MID, 0, 22);
            lv_obj_remove_flag(lid, LV_OBJ_FLAG_HIDDEN);
        }
    };
    apply_bot_lid(lid_bot_left_, l_bot_h, face_cache_.l_bot_h, force);
    apply_bot_lid(lid_bot_right_, r_bot_h, face_cache_.r_bot_h, force);

    if (force || glint_vis != face_cache_.glint_vis) {
        face_cache_.glint_vis = glint_vis;
        lv_obj_t* glints[4] = {eye_left_glint_main_, eye_left_glint_sub_,
                               eye_right_glint_main_, eye_right_glint_sub_};
        for (lv_obj_t* g : glints) {
            if (!g) continue;
            if (glint_vis) {
                lv_obj_remove_flag(g, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(g, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
    if (glint_vis && (force || glint_big != face_cache_.glint_big)) {
        face_cache_.glint_big = glint_big;
        if (eye_left_glint_main_) lv_obj_set_size(eye_left_glint_main_, glint_big, glint_big);
        if (eye_right_glint_main_) lv_obj_set_size(eye_right_glint_main_, glint_big, glint_big);
    }
    if (glint_vis && (force || gaze_x_ != face_cache_.gaze_x || gaze_y_ != face_cache_.gaze_y)) {
        face_cache_.gaze_x = gaze_x_;
        face_cache_.gaze_y = gaze_y_;
        int gx = gaze_x_ / 4;
        int gy = gaze_y_ / 4;
        if (eye_left_glint_main_) lv_obj_align(eye_left_glint_main_, LV_ALIGN_TOP_RIGHT, -9 + gx, 9 + gy);
        if (eye_right_glint_main_) lv_obj_align(eye_right_glint_main_, LV_ALIGN_TOP_RIGHT, -9 + gx, 9 + gy);
        if (eye_left_glint_sub_) lv_obj_align(eye_left_glint_sub_, LV_ALIGN_BOTTOM_LEFT, 10 + gx, -11 + gy);
        if (eye_right_glint_sub_) lv_obj_align(eye_right_glint_sub_, LV_ALIGN_BOTTOM_LEFT, 10 + gx, -11 + gy);
    }

    if (force || cheeks_vis != face_cache_.cheeks_vis) {
        face_cache_.cheeks_vis = cheeks_vis;
        if (cheek_left_) {
            if (cheeks_vis) lv_obj_remove_flag(cheek_left_, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(cheek_left_, LV_OBJ_FLAG_HIDDEN);
        }
        if (cheek_right_) {
            if (cheeks_vis) lv_obj_remove_flag(cheek_right_, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(cheek_right_, LV_OBJ_FLAG_HIDDEN);
        }
    }

    // =========================================================================
    // BOQUINHA BMO SINCRONIZADA COM A FALA, OLHAR E EMOÇÕES
    // =========================================================================
    MouthMode m_mode = MouthMode::SmileArc;
    int mw = 56;
    int mh = 22;
    int mx = (gaze_x_ / 3) + shake_x;
    int my = 46 + (gaze_y_ / 3) + (bounce_y / 2);
    bool tongue = false;

    if (voice_state_ == VoiceState::Speaking) {
        // Animação silábica orgânica (10 quadros fluídos sincronizados durante a fala!)
        struct SpeechFrame {
            MouthMode mode;
            int w;
            int h;
            bool tongue;
        };
        static constexpr SpeechFrame kSpeakFrames[10] = {
            {MouthMode::OpenD, 62, 34, true},
            {MouthMode::OpenD, 52, 24, true},
            {MouthMode::OpenO, 30, 30, false},
            {MouthMode::OpenD, 66, 30, true},
            {MouthMode::SmileArc, 48, 16, false},
            {MouthMode::OpenD, 58, 36, true},
            {MouthMode::OpenO, 26, 24, false},
            {MouthMode::OpenD, 60, 28, true},
            {MouthMode::OpenD, 46, 20, false},
            {MouthMode::OpenD, 64, 34, true},
        };
        const auto& sf = kSpeakFrames[anim_tick_ % 10];
        m_mode = sf.mode;
        mw = sf.w;
        mh = sf.h;
        tongue = sf.tongue;
        if (effective_mood == VisualMood::Laughing) {
            m_mode = MouthMode::OpenD;
            mw = 68;
            mh = 36 + ((anim_tick_ & 1U) ? 4 : 0);
            tongue = true;
        }
    } else if (wake_anim_ticks_ > 2) {
        m_mode = MouthMode::OpenD;
        mw = 64;
        mh = 32;
        tongue = true;
    } else {
        switch (effective_mood) {
            case VisualMood::Laughing:
                m_mode = MouthMode::OpenD;
                mw = 68;
                mh = 36 + ((anim_tick_ & 1U) ? 3 : 0);
                tongue = true;
                break;
            case VisualMood::Loving:
                m_mode = MouthMode::OpenD;
                mw = 58;
                mh = 28;
                tongue = true;
                break;
            case VisualMood::Surprised:
            case VisualMood::Observing:
                m_mode = MouthMode::OpenO;
                mw = 32;
                mh = 34;
                tongue = false;
                break;
            case VisualMood::Thinking:
            case VisualMood::Questioning:
            case VisualMood::Measuring:
                m_mode = MouthMode::FlatSide;
                mw = 28;
                mh = 7;
                mx += 12;
                break;
            case VisualMood::Sad:
                m_mode = MouthMode::SadArc;
                mw = 48;
                mh = 18;
                my += 4;
                break;
            case VisualMood::Grumpy:
                m_mode = MouthMode::FlatSide;
                mw = 36;
                mh = 8;
                my += 2;
                break;
            case VisualMood::Sleepy: {
                // Respiração calma dormindo ("o" pequenininho abrindo e fechando devagar)
                bool inhale = ((anim_tick_ >> 3) & 1U) != 0;
                m_mode = MouthMode::OpenO;
                mw = inhale ? 22 : 16;
                mh = inhale ? 20 : 14;
                my += 4;
                break;
            }
            case VisualMood::Happy:
            case VisualMood::Neutral:
            default:
                if (voice_state_ == VoiceState::Listening) {
                    // Ouvindo atento: sorrisinho fofo levemente mais compacto e vivo
                    m_mode = MouthMode::SmileArc;
                    mw = 50 + (((anim_tick_ >> 2) & 1U) ? 4 : 0);
                    mh = 20;
                } else {
                    m_mode = MouthMode::SmileArc;
                    mw = 56;
                    mh = 22;
                }
                break;
        }
    }

    RenderBmoMouth(m_mode, mw, mh, mx, my, tongue, force);
#else
    (void)force;
#endif
}

void LewayK10Display::ApplyPortraitMoodGeometry(bool blinking) {
    if (!eye_left_ || !eye_right_) return;

    if (blinking) {
        lv_obj_set_size(eye_left_, 15, 3);
        lv_obj_set_size(eye_right_, 15, 3);
        lv_obj_align(eye_left_, LV_ALIGN_CENTER, -14, 0);
        lv_obj_align(eye_right_, LV_ALIGN_CENTER, 14, 0);
        return;
    }

    VisualMood effective_mood =
        (voice_state_ == VoiceState::Thinking) ? VisualMood::Thinking : current_mood_;

    switch (effective_mood) {
        case VisualMood::Laughing:
        case VisualMood::Happy:
            lv_obj_set_size(eye_left_, 15, 14);
            lv_obj_set_size(eye_right_, 15, 14);
            lv_obj_align(eye_left_, LV_ALIGN_CENTER, -14, -3);
            lv_obj_align(eye_right_, LV_ALIGN_CENTER, 14, -3);
            break;
        case VisualMood::Observing:
        case VisualMood::Surprised:
            lv_obj_set_size(eye_left_, 15, 21);
            lv_obj_set_size(eye_right_, 15, 21);
            lv_obj_align(eye_left_, LV_ALIGN_CENTER, -14, -2);
            lv_obj_align(eye_right_, LV_ALIGN_CENTER, 14, -2);
            break;
        case VisualMood::Measuring:
        case VisualMood::Thinking:
        case VisualMood::Questioning:
            lv_obj_set_size(eye_left_, 13, 16);
            lv_obj_set_size(eye_right_, 13, 10);
            lv_obj_align(eye_left_, LV_ALIGN_CENTER, -10, -4);
            lv_obj_align(eye_right_, LV_ALIGN_CENTER, 17, -3);
            break;
        case VisualMood::Sad:
            lv_obj_set_size(eye_left_, 13, 10);
            lv_obj_set_size(eye_right_, 13, 10);
            lv_obj_align(eye_left_, LV_ALIGN_CENTER, -14, 4);
            lv_obj_align(eye_right_, LV_ALIGN_CENTER, 14, 4);
            break;
        case VisualMood::Sleepy:
        case VisualMood::Grumpy:
            lv_obj_set_size(eye_left_, 15, 5);
            lv_obj_set_size(eye_right_, 15, 5);
            lv_obj_align(eye_left_, LV_ALIGN_CENTER, -14, 2);
            lv_obj_align(eye_right_, LV_ALIGN_CENTER, 14, 2);
            break;
        case VisualMood::Loving:
        case VisualMood::Neutral:
        default:
            lv_obj_set_size(eye_left_, 13, 18);
            lv_obj_set_size(eye_right_, 13, 18);
            lv_obj_align(eye_left_, LV_ALIGN_CENTER, -14, -2);
            lv_obj_align(eye_right_, LV_ALIGN_CENTER, 14, -2);
            break;
    }
}

void LewayK10Display::UpdateAuraSizes(int outer_d, int mid_d, int core_d) {
    if (aura_outer_ && outer_d != last_outer_d_) {
        last_outer_d_ = outer_d;
        lv_obj_set_size(aura_outer_, outer_d, outer_d);
        lv_obj_center(aura_outer_);
    }
    if (aura_mid_ && mid_d != last_mid_d_) {
        last_mid_d_ = mid_d;
        lv_obj_set_size(aura_mid_, mid_d, mid_d);
        lv_obj_center(aura_mid_);
    }
    if (aura_core_ && core_d != last_core_d_) {
        last_core_d_ = core_d;
        lv_obj_set_size(aura_core_, core_d, core_d);
        lv_obj_center(aura_core_);
    }
}

void LewayK10Display::AnimTimerCb(lv_timer_t* timer) {
    auto* self = static_cast<LewayK10Display*>(lv_timer_get_user_data(timer));
    if (self != nullptr) {
        self->TickAnimation();
    }
}

void LewayK10Display::TickAnimation() {
    anim_tick_ += 1;

#if LEWAY_LANDSCAPE_EYES
    if (voice_state_ == VoiceState::Idle) {
        if (idle_ticks_ < 10000) idle_ticks_ += 1;
    } else {
        idle_ticks_ = 0;
    }

    if (wake_anim_ticks_ > 0) wake_anim_ticks_ -= 1;
    if (error_shake_ticks_ > 0) error_shake_ticks_ -= 1;

    if (blink_phase_ > 0) {
        if (blink_phase_ == 1) {
            blink_phase_ = ((anim_tick_ % 4) == 0 && idle_ticks_ < 350) ? 2 : 0;
        } else if (blink_phase_ == 2) {
            blink_phase_ = 3;
        } else {
            blink_phase_ = 0;
        }
    } else if (anim_tick_ >= next_blink_tick_ && idle_ticks_ <= 1050) {
        blink_phase_ = 1;
        next_blink_tick_ = anim_tick_ + 26 + (anim_tick_ % 24);
    }

    // Olhares espontâneos e suaves para os lados, cima e centro
    if (anim_tick_ >= next_gaze_tick_) {
        static constexpr int kIdleGazeX[8] = {0, -20, 0, 22, -16, 18, 0, -10};
        static constexpr int kIdleGazeY[8] = {0, -4, -6, -3, 6, 4, 0, -2};
        static constexpr int kListenGazeX[6] = {0, -14, 14, 0, -8, 8};
        static constexpr int kListenGazeY[6] = {-4, -6, -6, -2, -4, -4};
        static constexpr int kSpeakGazeX[6] = {0, 8, -8, 0, 12, -10};
        static constexpr int kSpeakGazeY[6] = {-2, -4, -2, -3, -5, -2};

        if (voice_state_ == VoiceState::Listening || voice_state_ == VoiceState::Thinking) {
            uint32_t idx = (anim_tick_ / 7) % 6;
            target_gaze_x_ = kListenGazeX[idx];
            target_gaze_y_ = kListenGazeY[idx];
            next_gaze_tick_ = anim_tick_ + 14 + (anim_tick_ % 10);
        } else if (voice_state_ == VoiceState::Speaking) {
            uint32_t idx = (anim_tick_ / 9) % 6;
            target_gaze_x_ = kSpeakGazeX[idx];
            target_gaze_y_ = kSpeakGazeY[idx];
            next_gaze_tick_ = anim_tick_ + 16 + (anim_tick_ % 10);
        } else if (idle_ticks_ > 850) {
            target_gaze_x_ = 0;
            target_gaze_y_ = 4;
            next_gaze_tick_ = anim_tick_ + 40;
        } else {
            uint32_t idx = (anim_tick_ / 5) % 8;
            target_gaze_x_ = kIdleGazeX[idx];
            target_gaze_y_ = kIdleGazeY[idx];
            next_gaze_tick_ = anim_tick_ + 22 + (anim_tick_ % 20);
        }
    }

    gaze_x_ = StepToward(gaze_x_, target_gaze_x_, 5);
    gaze_y_ = StepToward(gaze_y_, target_gaze_y_, 3);

    RenderBmoFace(false);
#else
    if (voice_state_ == VoiceState::Idle) {
        if (idle_ticks_ < 10000) idle_ticks_ += 1;
    } else {
        idle_ticks_ = 0;
    }

    // Retrato central XL permanece estável (142x142) enquanto os anéis da Aura pulsam até 216px ao redor
    static constexpr int kSpeakWave[6] = {2, 14, 24, 16, 6, 20};
    static constexpr int kListenWave[4] = {2, 10, 16, 8};
    static constexpr int kThinkWave[4] = {4, 12, 4, 16};
    static constexpr int kIdleWave[4] = {0, 4, 8, 4};

    if (voice_state_ == VoiceState::Speaking) {
        int delta = kSpeakWave[anim_tick_ % 6];
        UpdateAuraSizes(192 + delta, 166 + (delta * 2) / 3, 142);
    } else if (voice_state_ == VoiceState::Thinking) {
        int delta = kThinkWave[(anim_tick_ >> 1) % 4];
        UpdateAuraSizes(192 + delta, 166 + delta, 142);
    } else if (voice_state_ == VoiceState::Listening) {
        if ((anim_tick_ & 1U) == 0) {
            int delta = kListenWave[(anim_tick_ >> 1) % 4];
            UpdateAuraSizes(192 + delta, 166 + (delta / 2), 142);
        }
    } else {
        // Respiração calma em espera (pulso suave a cada ~1.2s)
        if ((anim_tick_ % 6) == 0) {
            int delta = kIdleWave[(anim_tick_ / 6) % 4];
            UpdateAuraSizes(192 + delta, 166 + (delta / 2), 142);
        }
    }
#endif
}
