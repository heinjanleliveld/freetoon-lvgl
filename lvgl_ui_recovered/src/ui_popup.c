/* ui_popup.c: a card over a dimmed screen. See ui_popup.h. */
#include "ui_popup.h"
#include "display.h"
#include "settings.h"
#include "theme.h"
#include "ui_style.h"
#include "i18n.h"
#include <string.h>

/* Design pixels (1024x600), scaled by SX/SY. */
#define POP_MARGIN     20    /* to every screen edge */
#define POP_RADIUS     16
#define POP_PAD        16
#define POP_GAP        10    /* between footer buttons */
#define POP_BTN_MIN_W  120
#define POP_BTN_MIN_W_S 130  /* a thumb on Toon 1; three answers still fit one row */
#define POP_MAX_TIMERS 4
#define POP_MAX_OPEN   6

typedef struct {
    int      (*on_close)(void *);
    void      * on_close_ud;
    void     (*on_delete)(void *);
    void      * on_delete_ud;
    lv_obj_t  * backdrop;
    lv_timer_t * timers[POP_MAX_TIMERS];
    int         n_timers;
    int         size;
} pop_state_t;

static lv_obj_t * g_open[POP_MAX_OPEN];   /* the popups that are open, the last one on top */
static int        g_n_open = 0;

static lv_coord_t btn_h(void) { return (DISP_VER < 600) ? 46 : 50; }

static pop_state_t * state_of(const ui_popup_t * p) {
    return (pop_state_t *)lv_obj_get_user_data(p->backdrop);
}

/* However the popup ends: tell the owner, stop the timers, leave the stack. */
static void on_deleted(lv_event_t * e) {
    pop_state_t * st = lv_event_get_user_data(e);
    for (int i = 0; i < g_n_open; i++) {
        if (g_open[i] == st->backdrop) {
            for (int j = i; j < g_n_open - 1; j++) g_open[j] = g_open[j + 1];
            g_n_open--;
            break;
        }
    }
    if (st->on_delete) st->on_delete(st->on_delete_ud);
    for (int i = 0; i < st->n_timers; i++) lv_timer_del(st->timers[i]);
    lv_mem_free(st);
}

/* The X and a tap on the dimmed area. Taps on the card never get here: the card takes them. */
static void on_close(lv_event_t * e) {
    pop_state_t * st = lv_event_get_user_data(e);
    if (st->on_close && st->on_close(st->on_close_ud)) return;
    lv_obj_del_async(st->backdrop);
}

ui_popup_t ui_popup_create(const char * title, ui_popup_size_t size, unsigned flags)
{
    ui_popup_t p;
    memset(&p, 0, sizeof p);
    p.size = size;
    const int light = settings.home_light_mode;
    const int danger = (flags & UI_POPUP_DANGER) != 0;

    p.backdrop = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(p.backdrop);
    lv_obj_set_size(p.backdrop, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_pos(p.backdrop, 0, 0);
    lv_obj_set_style_bg_color(p.backdrop, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(p.backdrop, light ? LV_OPA_40 : LV_OPA_70, 0);   /* 70 % is muddy on the light theme */
    lv_obj_clear_flag(p.backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(p.backdrop, LV_OBJ_FLAG_CLICKABLE);   /* it also blocks taps on the screen below */

    pop_state_t * st = lv_mem_alloc(sizeof *st);
    memset(st, 0, sizeof *st);
    st->backdrop = p.backdrop;
    st->size = size;
    lv_obj_add_event_cb(p.backdrop, on_deleted, LV_EVENT_DELETE, st);
    lv_obj_set_user_data(p.backdrop, st);
    if (g_n_open < POP_MAX_OPEN) g_open[g_n_open++] = p.backdrop;

    int tap_closes = size != UI_POPUP_S;
    if (flags & UI_POPUP_TAP_CLOSES) tap_closes = 1;
    if (flags & UI_POPUP_NO_TAP_CLOSE) tap_closes = 0;
    if (tap_closes) lv_obj_add_event_cb(p.backdrop, on_close, LV_EVENT_CLICKED, st);

    int with_x = size != UI_POPUP_S;
    if (flags & UI_POPUP_WITH_X) with_x = 1;
    if (flags & UI_POPUP_NO_X) with_x = 0;

    /* The card: fixed width; M a fixed height (FIT: as high as the content), S as high as its content. */
    const lv_coord_t max_w = DISP_HOR - 2 * SX(POP_MARGIN), max_h = DISP_VER - 2 * SY(POP_MARGIN);
    static const int W[2] = { 560, 700 }, H[2] = { 360, 420 };
    lv_coord_t cw = SX(W[size]), ch = SY(H[size]);
    if (cw > max_w) cw = max_w;
    if (ch > max_h) ch = max_h;
    const int fit = size == UI_POPUP_S || (flags & UI_POPUP_FIT);

    p.card = lv_obj_create(p.backdrop);
    lv_obj_set_width(p.card, cw);
    if (fit) {
        lv_obj_set_height(p.card, LV_SIZE_CONTENT);
        lv_obj_set_style_max_height(p.card, ch, 0);
    } else {
        lv_obj_set_height(p.card, ch);
    }
    lv_obj_center(p.card);
    lv_obj_set_style_bg_opa(p.card, LV_OPA_COVER, 0);
    if (danger) {
        lv_obj_set_style_bg_color(p.card, lv_color_hex(light ? 0xfdeeee : 0x2a1c1c), 0);
        lv_obj_set_style_border_color(p.card, lv_color_hex(UI_BAD), 0);
        lv_obj_set_style_border_width(p.card, 2, 0);
    } else {
        lv_obj_set_style_bg_color(p.card, lv_color_hex(THEME_CARD_BG), 0);
        lv_obj_set_style_border_color(p.card, lv_color_hex(THEME_BORDER), 0);
        lv_obj_set_style_border_width(p.card, light ? 1 : 0, 0);
    }
    lv_obj_set_style_radius(p.card, POP_RADIUS, 0);
    lv_obj_set_style_pad_all(p.card, SX(POP_PAD), 0);
    lv_obj_set_style_pad_row(p.card, SY(POP_PAD), 0);
    lv_obj_set_flex_flow(p.card, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(p.card, LV_OBJ_FLAG_SCROLLABLE);

    const int has_header = (title && title[0]) || with_x;
    if (has_header) {
        lv_obj_t * hdr = lv_obj_create(p.card);
        lv_obj_remove_style_all(hdr);
        lv_obj_set_size(hdr, LV_PCT(100), btn_h());
        lv_obj_clear_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);

        lv_coord_t x_w = (DISP_VER < 600) ? 60 : 70;
        if (with_x) {
            p.close = lv_btn_create(hdr);
            lv_obj_set_size(p.close, x_w, btn_h());
            lv_obj_align(p.close, LV_ALIGN_RIGHT_MID, 0, 0);
            lv_obj_set_style_bg_color(p.close, lv_color_hex(THEME_BTN_BG), 0);
            lv_obj_set_style_radius(p.close, 12, 0);
            lv_obj_set_ext_click_area(p.close, 15);
            lv_obj_add_event_cb(p.close, on_close, LV_EVENT_CLICKED, st);
            lv_obj_t * xl = lv_label_create(p.close);
            lv_label_set_text(xl, LV_SYMBOL_CLOSE);
            lv_obj_set_style_text_color(xl, lv_color_hex(THEME_TEXT_HI), 0);
            lv_obj_set_style_text_font(xl, SF(22), 0);
            lv_obj_center(xl);
        }
        if (title && title[0]) {
            p.title = lv_label_create(hdr);
            lv_obj_set_style_text_color(p.title, lv_color_hex(danger ? THEME_WARN_ORANGE : THEME_TEXT_HI), 0);
            lv_obj_set_style_text_font(p.title, SF(22), 0);
            lv_label_set_long_mode(p.title, LV_LABEL_LONG_DOT);
            lv_obj_set_width(p.title, cw - 2 * SX(POP_PAD) - (with_x ? x_w + SX(POP_GAP) : 0));
            lv_label_set_text(p.title, title);
            lv_obj_align(p.title, LV_ALIGN_LEFT_MID, 0, 0);
        }
    }

    /* Content: the free room between header and footer. It scrolls on M; on S it is as high as its content. */
    p.content = lv_obj_create(p.card);
    lv_obj_remove_style_all(p.content);
    lv_obj_set_width(p.content, LV_PCT(100));
    if (size == UI_POPUP_S) {
        /* as high as its text, but never so high that the buttons are pushed out of the card */
        lv_obj_set_height(p.content, LV_SIZE_CONTENT);
        lv_obj_set_style_max_height(p.content, ch - 2 * SX(POP_PAD) - 2 * btn_h() - 4 * SY(POP_PAD), 0);
        lv_obj_set_scroll_dir(p.content, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(p.content, LV_SCROLLBAR_MODE_AUTO);
    } else {
        if (fit) {   /* as high as the content, but not past the card: leave room for header, message and footer */
            lv_obj_set_height(p.content, LV_SIZE_CONTENT);
            lv_obj_set_style_max_height(p.content, ch - 2 * SX(POP_PAD) - 2 * btn_h() - 4 * SY(POP_PAD), 0);
        } else {
            lv_obj_set_flex_grow(p.content, 1);
        }
        lv_obj_set_scroll_dir(p.content, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(p.content, LV_SCROLLBAR_MODE_AUTO);
    }
    return p;
}

lv_obj_t * ui_popup_add_button(ui_popup_t * p, const char * text, lv_event_cb_t cb, void * user_data,
                               ui_popup_btn_style_t style)
{
    if (!p->footer) {
        p->footer = lv_obj_create(p->card);
        lv_obj_remove_style_all(p->footer);
        lv_obj_set_size(p->footer, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(p->footer, LV_FLEX_FLOW_ROW_WRAP);   /* four buttons do not fit one row on Toon 1 */
        lv_obj_set_flex_align(p->footer, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(p->footer, SX(POP_GAP), 0);
        lv_obj_set_style_pad_row(p->footer, SX(POP_GAP), 0);
        lv_obj_clear_flag(p->footer, LV_OBJ_FLAG_SCROLLABLE);
    }
    uint32_t bg = THEME_BTN_BG;
    if (style == UI_POPUP_BTN_ACCENT) bg = THEME_BTN_ACCENT;
    else if (style == UI_POPUP_BTN_OK) bg = UI_OK_BG;
    else if (style == UI_POPUP_BTN_BAD) bg = UI_BAD_BG;

    lv_obj_t * b = lv_btn_create(p->footer);
    lv_obj_set_height(b, btn_h());
    lv_obj_set_width(b, LV_SIZE_CONTENT);
    lv_obj_set_style_min_width(b, SX(p->size == UI_POPUP_S ? POP_BTN_MIN_W_S : POP_BTN_MIN_W), 0);
    lv_obj_set_style_pad_hor(b, SX(12), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
    lv_obj_set_style_radius(b, 12, 0);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user_data);
    lv_obj_t * l = lv_label_create(b);
    lv_label_set_text(l, text ? text : "");
    lv_obj_set_style_text_color(l, lv_color_hex(THEME_TEXT_HI), 0);
    lv_obj_set_style_text_font(l, SF(18), 0);
    lv_obj_center(l);
    return b;
}

void ui_popup_set_message(ui_popup_t * p, const char * text, int is_error)
{
    if (!text || !text[0]) {
        if (p->message) lv_obj_add_flag(p->message, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (!p->message) {
        p->message = lv_label_create(p->card);
        lv_obj_set_width(p->message, LV_PCT(100));
        lv_label_set_long_mode(p->message, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_font(p->message, SF(16), 0);
        /* above the buttons, whenever they are added */
        if (p->footer) lv_obj_move_to_index(p->message, (int32_t)lv_obj_get_index(p->footer));
    }
    lv_obj_clear_flag(p->message, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_text_color(p->message, lv_color_hex(is_error ? THEME_WARN_ORANGE : THEME_TEXT_DIM), 0);
    lv_label_set_text(p->message, text);
}

lv_timer_t * ui_popup_add_timer(ui_popup_t * p, lv_timer_cb_t cb, uint32_t period_ms, void * user_data)
{
    pop_state_t * st = state_of(p);
    if (st->n_timers >= POP_MAX_TIMERS) return NULL;
    lv_timer_t * t = lv_timer_create(cb, period_ms, user_data);
    st->timers[st->n_timers++] = t;
    return t;
}

void ui_popup_set_on_close(ui_popup_t * p, int (*cb)(void *), void * user_data)
{
    pop_state_t * st = state_of(p);
    st->on_close = cb;
    st->on_close_ud = user_data;
}

void ui_popup_set_on_delete(ui_popup_t * p, void (*cb)(void *), void * user_data)
{
    pop_state_t * st = state_of(p);
    st->on_delete = cb;
    st->on_delete_ud = user_data;
}

void ui_popup_close(const ui_popup_t * p)
{
    lv_obj_del_async(p->backdrop);
}

void ui_popup_close_all(void)
{
    while (g_n_open > 0) lv_obj_del(g_open[g_n_open - 1]);   /* each delete leaves the stack in on_deleted */
}

int ui_popup_count(void)
{
    return g_n_open;
}

/* ---- ui_popup_ask ---------------------------------------------------------------------------- */
typedef struct { void * ask; int answer; } ask_btn_t;   /* what a button hands to the click handler */

typedef struct {
    int      (*on_answer)(int, ui_popup_t *, void *);
    void      * user_data;
    ui_popup_t  popup;
    ask_btn_t   btn[4];
    int         answered;                          /* a second tap before the close does nothing */
} ask_state_t;

static void ask_free(lv_event_t * e) { lv_mem_free(lv_event_get_user_data(e)); }

static void ask_clicked(lv_event_t * e)
{
    ask_btn_t * b = lv_event_get_user_data(e);
    ask_state_t * st = b->ask;
    if (st->answered) return;
    st->answered = 1;
    int keep = st->on_answer ? st->on_answer(b->answer, &st->popup, st->user_data) : 0;
    if (keep) st->answered = 0;
    else ui_popup_close(&st->popup);
}

ui_popup_t ui_popup_ask(const ui_ask_t * a)
{
    ui_popup_t p = ui_popup_create(a->title, UI_POPUP_S, a->flags);

    p.text = lv_label_create(p.content);
    lv_obj_set_width(p.text, LV_PCT(100));
    lv_label_set_long_mode(p.text, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(p.text, lv_color_hex(THEME_TEXT_HI), 0);
    lv_obj_set_style_text_font(p.text, SF(18), 0);
    lv_label_set_text(p.text, a->text ? a->text : "");

    ask_state_t * st = lv_mem_alloc(sizeof *st);
    memset(st, 0, sizeof *st);
    st->on_answer = a->on_answer;
    st->user_data = a->user_data;
    st->popup = p;
    lv_obj_add_event_cb(p.card, ask_free, LV_EVENT_DELETE, st);

    st->btn[0].ask = st; st->btn[0].answer = 0;
    ui_popup_add_button(&p, a->cancel ? a->cancel : tr("Annuleren", "Cancel"), ask_clicked, &st->btn[0],
                        UI_POPUP_BTN_NEUTRAL);
    if (a->yes) {
        st->btn[1].ask = st; st->btn[1].answer = 1;
        ui_popup_add_button(&p, a->yes, ask_clicked, &st->btn[1], a->yes_style);
    }
    if (a->yes2) {
        st->btn[2].ask = st; st->btn[2].answer = 2;
        ui_popup_add_button(&p, a->yes2, ask_clicked, &st->btn[2], a->yes2_style);
    }
    if (a->yes3) {
        st->btn[3].ask = st; st->btn[3].answer = 3;
        ui_popup_add_button(&p, a->yes3, ask_clicked, &st->btn[3], a->yes3_style);
    }
    st->popup = p;   /* footer exists now */
    return p;
}
