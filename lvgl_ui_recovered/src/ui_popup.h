#ifndef UI_POPUP_H
#define UI_POPUP_H

/* ui_popup: a card over a dimmed screen (docs/ui-polish/STYLEGUIDE.md, popups).
 *
 *   +------------------------------------------+
 *   |  Title                              [ X ] |   header (title and X are optional)
 *   |------------------------------------------|
 *   |  content                                  |   your widgets go in `content`
 *   |  message line (optional)                  |   ui_popup_set_message()
 *   |                     [ Cancel ]  [ Save ]  |   footer: buttons, right aligned
 *   +------------------------------------------+
 *
 * The popup lives on lv_layer_top(), so it covers whatever screen is open (or another popup:
 * popups stack) and stays put when that screen scrolls. Sizes (design px, scaled to the device):
 *   S  560 wide, as high as its content (up to 360)  a question with two to four buttons
 *   M  700 x 420                                      a form or a picker; the content scrolls
 * Anything bigger is a page, not a popup: see ui_page.h (UI_PAGE_OVERLAY).
 * A popup keeps 20 px (design) from every screen edge, so it shrinks on a small screen.
 *
 * It closes with the X (not on S), with a tap on the dimmed area (not on S: a stray tap must not answer a
 * question), with ui_popup_close(), and when something deletes its backdrop. Whatever ends it,
 * the on-delete hook runs and its timers are deleted: reset your pointers there.
 * For a full-screen page on the top layer see UI_PAGE_OVERLAY in ui_page.h. */

#include "lvgl.h"

typedef enum { UI_POPUP_S, UI_POPUP_M } ui_popup_size_t;

enum {
    UI_POPUP_NO_X         = 1u << 0,   /* no close button (the default for S: it has buttons) */
    UI_POPUP_WITH_X       = 1u << 1,   /* a close button on S as well */
    UI_POPUP_TAP_CLOSES   = 1u << 2,   /* a tap on the dimmed area closes (the default for M and L) */
    UI_POPUP_NO_TAP_CLOSE = 1u << 3,   /* it does not (the default for S) */
    UI_POPUP_FIT          = 1u << 4,   /* M: as high as the content, up to the size's height */
    UI_POPUP_DANGER       = 1u << 5,   /* red tinted card, red border, warm title: for what cannot be undone */
};

typedef struct {
    lv_obj_t * backdrop;   /* the dimmed full-screen layer; deleting it deletes the popup */
    lv_obj_t * card;
    lv_obj_t * title;      /* NULL without a title */
    lv_obj_t * close;      /* NULL without an X */
    lv_obj_t * content;    /* put your widgets here; scrolls on M */
    lv_obj_t * text;       /* the question of ui_popup_ask(); NULL for other popups */
    lv_obj_t * message;    /* NULL until ui_popup_set_message() */
    lv_obj_t * footer;     /* NULL until the first ui_popup_add_button() */
    ui_popup_size_t size;
} ui_popup_t;

typedef enum {
    UI_POPUP_BTN_NEUTRAL = 0,   /* grey (cancel) */
    UI_POPUP_BTN_ACCENT,        /* the main action */
    UI_POPUP_BTN_OK,            /* green */
    UI_POPUP_BTN_BAD,           /* red (delete, restart) */
} ui_popup_btn_style_t;

/* Create and show a popup. `title` may be NULL. */
ui_popup_t ui_popup_create(const char * title, ui_popup_size_t size, unsigned flags);

/* A button in the footer, right aligned, the first one added is the leftmost. At least 130 wide on
 * S (a thumb on Toon 1), 120 otherwise. `cb` gets LV_EVENT_CLICKED; it closes the popup with
 * ui_popup_close() when it is done. */
lv_obj_t * ui_popup_add_button(ui_popup_t * p, const char * text, lv_event_cb_t cb, void * user_data,
                               ui_popup_btn_style_t style);

/* One line of text under the content, above the buttons: a hint, or an error (is_error: orange).
 * NULL or "" hides it. The popup stays open on an error: that is up to you. */
void ui_popup_set_message(ui_popup_t * p, const char * text, int is_error);

/* A timer that dies with the popup (up to 4). */
lv_timer_t * ui_popup_add_timer(ui_popup_t * p, lv_timer_cb_t cb, uint32_t period_ms, void * user_data);

/* What the X and a tap on the dimmed area do first. Return 0 and the popup closes; return 1 and
 * the popup stays (a form with unsaved input asks first, for instance). */
void ui_popup_set_on_close(ui_popup_t * p, int (*cb)(void * user_data), void * user_data);

/* Runs when the popup is deleted, however it ended (X, tap, ui_popup_close(), close_all, its screen
 * going away). Set your pointers to NULL here. The popup's objects are being deleted: do not use them. */
void ui_popup_set_on_delete(ui_popup_t * p, void (*cb)(void * user_data), void * user_data);

/* Close it (asynchronously: safe from inside one of its own button callbacks). */
void ui_popup_close(const ui_popup_t * p);

/* Close every popup at once. */
void ui_popup_close_all(void);

/* How many popups are open (the screen stack can use it to keep the top layer visible). */
int ui_popup_count(void);

/* ---- A question ------------------------------------------------------------------------------
 * Most popups ask something: a title, one text, [Cancel] and one or two answers. No X, no tap
 * outside (S), the question in one wrapped text, the buttons right aligned, the cancel button grey
 * on the left. ui_popup_ask() builds exactly that and calls you back with the answer. */
typedef struct {
    const char * title;          /* may be NULL */
    const char * text;           /* the question */
    const char * cancel;         /* NULL: "Annuleren" / "Cancel" */
    const char * yes;            /* the main answer (answer 1) */
    ui_popup_btn_style_t yes_style;    /* ACCENT, or BAD for what cannot be undone, or OK */
    const char * yes2;           /* an optional second answer (answer 2), right of the first; NULL: none */
    ui_popup_btn_style_t yes2_style;
    const char * yes3;           /* an optional third answer (answer 3); NULL: none. Four buttons wrap onto two rows. */
    ui_popup_btn_style_t yes3_style;
    unsigned flags;              /* UI_POPUP_DANGER, ... (the rest as for ui_popup_create) */
    /* answer: 0 cancel, 1 yes, 2 yes2, 3 yes3. Return 0 and the popup closes; return 1 and it stays open:
     * change `p->text`, hide `p->footer`, show progress. It is never called twice for one tap. */
    int (*on_answer)(int answer, ui_popup_t * p, void * user_data);
    void * user_data;
} ui_ask_t;

/* Show a question (size S). The on-close hook and on-delete hook of ui_popup work on the result too. */
ui_popup_t ui_popup_ask(const ui_ask_t * a);

#endif /* UI_POPUP_H */
