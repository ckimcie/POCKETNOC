#pragma once
#include <Arduino.h>
#include <lvgl.h>
#include <cctype>

namespace rfui { namespace theme {

// Sonar palette: deep navy, cyan primary, amber/red for notable/alert.
inline lv_color_t bg()        { return lv_color_hex(0x04101A); }
inline lv_color_t surface()   { return lv_color_hex(0x071822); }
inline lv_color_t surfaceHi() { return lv_color_hex(0x0E2A38); }
inline lv_color_t line()      { return lv_color_hex(0x12475E); }
inline lv_color_t text()      { return lv_color_hex(0xBFEFFF); }
inline lv_color_t textDim()   { return lv_color_hex(0x3D8CA8); }
inline lv_color_t accent()    { return lv_color_hex(0x4DE3FF); }
inline lv_color_t good()      { return lv_color_hex(0x6EE7A0); }
inline lv_color_t warn()      { return lv_color_hex(0xFFB84D); }
inline lv_color_t bad()       { return lv_color_hex(0xFF5C4D); }
inline lv_color_t violet()    { return lv_color_hex(0x9C8CFF); }
inline lv_color_t blue()      { return lv_color_hex(0x4D9CFF); }

inline lv_color_t signalColor(int rssi) {
    if (rssi >= -60) return good();
    if (rssi >= -75) return warn();
    return bad();
}

inline void plain(lv_obj_t* o) {
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(o, LV_SCROLLBAR_MODE_OFF);
}

// Square panel, 1px line border.
inline lv_obj_t* hudPanel(lv_obj_t* parent, lv_color_t edge) {
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_set_style_radius(o, 0, 0);
    lv_obj_set_style_bg_color(o, surface(), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(o, edge, 0);
    lv_obj_set_style_border_width(o, 1, 0);
    lv_obj_set_style_pad_all(o, 6, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(o, LV_SCROLLBAR_MODE_OFF);
    return o;
}

// Kept so not-yet-redesigned screens still compile.
inline lv_obj_t* bracketPanel(lv_obj_t* parent, lv_color_t c) { return hudPanel(parent, c); }
inline lv_obj_t* neonBox(lv_obj_t* parent, lv_color_t c)      { return hudPanel(parent, c); }
inline lv_obj_t* card(lv_obj_t* parent, lv_color_t edge, int h) {
    lv_obj_t* c = hudPanel(parent, edge);
    lv_obj_set_size(c, lv_pct(100), h);
    return c;
}

inline lv_obj_t* hudLabel(lv_obj_t* parent, const char* txt, lv_color_t c, const lv_font_t* font) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, c, 0);
    lv_obj_set_style_text_letter_space(l, 1, 0);
    lv_label_set_text(l, txt);
    return l;
}

inline lv_obj_t* pill(lv_obj_t* parent, const char* txt, lv_color_t fg, lv_color_t bgc) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(l, fg, 0);
    lv_obj_set_style_text_letter_space(l, 1, 0);
    lv_obj_set_style_bg_color(l, bgc, 0);
    lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(l, 0, 0);
    lv_obj_set_style_pad_hor(l, 7, 0);
    lv_obj_set_style_pad_ver(l, 3, 0);
    lv_label_set_text(l, txt);
    return l;
}

static inline void pulseCb(void* o, int32_t v) {
    lv_obj_set_style_bg_opa((lv_obj_t*)o, (lv_opa_t)v, 0);
}

inline lv_obj_t* pulseDot(lv_obj_t* parent, lv_color_t c) {
    lv_obj_t* d = lv_obj_create(parent);
    plain(d);
    lv_obj_set_size(d, 8, 8);
    lv_obj_set_style_radius(d, 0, 0);
    lv_obj_set_style_bg_color(d, c, 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, d);
    lv_anim_set_exec_cb(&a, pulseCb);
    lv_anim_set_values(&a, 60, 255);
    lv_anim_set_time(&a, 700);
    lv_anim_set_playback_time(&a, 700);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);
    return d;
}

inline void screenRoot(lv_obj_t* r) {
    lv_obj_set_size(r, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(r, bg(), 0);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(r, 0, 0);
    lv_obj_set_style_text_color(r, text(), 0);
    lv_obj_set_style_pad_all(r, 8, 0);
    lv_obj_set_style_pad_row(r, 6, 0);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(r, LV_SCROLLBAR_MODE_OFF);
}

// Header strip: dot (child 0), title (child 1), uptime (child 2).
inline lv_obj_t* header(lv_obj_t* parent, const char* symbol, lv_color_t symColor,
                        const char* title, lv_obj_t** clockOut) {
    (void)symbol;
    lv_obj_t* h = lv_obj_create(parent);
    plain(h);
    lv_obj_set_size(h, lv_pct(100), 24);
    lv_obj_set_style_border_side(h, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(h, line(), 0);
    lv_obj_set_style_border_width(h, 1, 0);
    lv_obj_set_style_pad_bottom(h, 4, 0);
    lv_obj_set_flex_flow(h, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(h, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(h, 7, 0);

    pulseDot(h, symColor);
    lv_obj_t* t = hudLabel(h, title, textDim(), &lv_font_montserrat_12);
    lv_obj_set_flex_grow(t, 1);

    if (clockOut) {
        lv_obj_t* c = lv_label_create(h);
        lv_obj_set_style_text_font(c, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(c, textDim(), 0);
        lv_label_set_text(c, "UP 0M");
        *clockOut = c;
    }
    return h;
}

inline void setUptime(lv_obj_t* label) {
    unsigned m = (unsigned)(millis() / 60000UL);
    if (m < 60) lv_label_set_text_fmt(label, "UP %uM", m);
    else        lv_label_set_text_fmt(label, "UP %uH%02uM", m / 60, m % 60);
}

inline lv_obj_t* banner(lv_obj_t* parent, lv_color_t c, const char* txt) {
    lv_obj_t* box = hudPanel(parent, c);
    lv_obj_set_size(box, lv_pct(100), 26);
    lv_obj_set_style_pad_all(box, 4, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(box, 7, 0);
    pulseDot(box, c);
    return hudLabel(box, txt, c, &lv_font_montserrat_12);
}

inline void setBanner(lv_obj_t* label, const char* txt, lv_color_t c) {
    lv_obj_t* box = lv_obj_get_parent(label);
    char up[48];
    size_t i = 0;
    for (; txt[i] && i < sizeof(up) - 1; i++) up[i] = toupper((unsigned char)txt[i]);
    up[i] = 0;
    lv_label_set_text(label, up);
    lv_obj_set_style_text_color(label, c, 0);
    lv_obj_set_style_border_color(box, c, 0);
    lv_obj_set_style_bg_color(lv_obj_get_child(box, 0), c, 0);
}

inline lv_obj_t* statStrip(lv_obj_t* parent, lv_color_t c, int h) {
    lv_obj_t* s = hudPanel(parent, c);
    lv_obj_set_size(s, lv_pct(100), h);
    lv_obj_set_flex_flow(s, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(s, 2, 0);
    return s;
}

inline lv_obj_t* statCell(lv_obj_t* strip, const char* title) {
    lv_obj_t* c = lv_obj_create(strip);
    plain(c);
    lv_obj_set_size(c, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    hudLabel(c, title, textDim(), &lv_font_montserrat_12);
    lv_obj_t* v = lv_label_create(c);
    lv_obj_set_style_text_font(v, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(v, accent(), 0);
    lv_label_set_text(v, "--");
    return v;
}

// ---------- Radar widget: rings, crosshair, rotating sweep, contact dots ----------
static const int RADAR_DOTS = 10;
struct Radar {
    lv_obj_t* root;
    lv_obj_t* sweep;
    lv_obj_t* dots[RADAR_DOTS];
    int r;
};

static inline void radarSweepCb(void* o, int32_t v) {
    lv_arc_set_rotation((lv_obj_t*)o, (int16_t)((270 + v) % 360));
}

inline Radar radarCreate(lv_obj_t* parent, int d) {
    Radar R;
    R.r = d / 2 - 4;
    R.root = lv_obj_create(parent);
    plain(R.root);
    lv_obj_set_size(R.root, d, d);

    for (int k = 1; k <= 4; k++) {
        lv_obj_t* ring = lv_obj_create(R.root);
        plain(ring);
        int s = d * k / 4;
        lv_obj_set_size(ring, s, s);
        lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(ring, 1, 0);
        lv_obj_set_style_border_color(ring, line(), 0);
        lv_obj_align(ring, LV_ALIGN_CENTER, 0, 0);
    }
    lv_obj_t* hl = lv_obj_create(R.root);
    plain(hl);
    lv_obj_set_size(hl, d, 1);
    lv_obj_set_style_bg_opa(hl, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(hl, line(), 0);
    lv_obj_align(hl, LV_ALIGN_CENTER, 0, 0);
    lv_obj_t* vl = lv_obj_create(R.root);
    plain(vl);
    lv_obj_set_size(vl, 1, d);
    lv_obj_set_style_bg_opa(vl, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(vl, line(), 0);
    lv_obj_align(vl, LV_ALIGN_CENTER, 0, 0);

    // Sweep wedge: an arc as wide as its radius becomes a filled pie slice.
    R.sweep = lv_arc_create(R.root);
    lv_obj_set_size(R.sweep, d, d);
    lv_obj_remove_style(R.sweep, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(R.sweep, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(R.sweep, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(R.sweep, 0, 0);
    lv_obj_set_style_pad_all(R.sweep, 0, 0);
    lv_obj_set_style_arc_opa(R.sweep, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_arc_width(R.sweep, d / 2, LV_PART_MAIN);
    lv_obj_set_style_arc_width(R.sweep, d / 2, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(R.sweep, false, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(R.sweep, accent(), LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(R.sweep, LV_OPA_30, LV_PART_INDICATOR);
    lv_arc_set_bg_angles(R.sweep, 0, 360);
    lv_arc_set_angles(R.sweep, 0, 50);
    lv_obj_align(R.sweep, LV_ALIGN_CENTER, 0, 0);

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, R.sweep);
    lv_anim_set_exec_cb(&a, radarSweepCb);
    lv_anim_set_values(&a, 0, 360);
    lv_anim_set_time(&a, 3000);
    lv_anim_set_path_cb(&a, lv_anim_path_linear);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);

    for (int i = 0; i < RADAR_DOTS; i++) {
        lv_obj_t* dot = lv_obj_create(R.root);
        plain(dot);
        lv_obj_set_size(dot, 6, 6);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(dot, accent(), 0);
        lv_obj_add_flag(dot, LV_OBJ_FLAG_HIDDEN);
        R.dots[i] = dot;
    }
    return R;
}

// Place dot i from a hash (angle + distance) and show it.
inline void radarDot(Radar& R, int i, uint32_t h, lv_color_t c) {
    if (i < 0 || i >= RADAR_DOTS) return;
    int angle = (int)(h % 360);
    int span = R.r * 65 / 100;
    int rad = R.r * 25 / 100 + (int)((h / 360) % (uint32_t)span);
    int x = (rad * lv_trigo_cos((int16_t)angle)) >> 15;
    int y = (rad * lv_trigo_sin((int16_t)angle)) >> 15;
    lv_obj_set_style_bg_color(R.dots[i], c, 0);
    lv_obj_align(R.dots[i], LV_ALIGN_CENTER, x, y);
    lv_obj_clear_flag(R.dots[i], LV_OBJ_FLAG_HIDDEN);
}

inline void radarHideFrom(Radar& R, int from) {
    for (int i = from; i < RADAR_DOTS; i++) lv_obj_add_flag(R.dots[i], LV_OBJ_FLAG_HIDDEN);
}

inline void radarAlert(Radar& R, bool on) {
    lv_obj_set_style_arc_color(R.sweep, on ? bad() : accent(), LV_PART_INDICATOR);
}

}} // namespace rfui::theme
