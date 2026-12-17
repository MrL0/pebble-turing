/**
 * Turing watch face.
 *
 * Sliding-digit engine adapted from Enigma+ by @neon
 *   (https://github.com/sdneon/Enigma-plus), derived from @chadheim's slider.
 * Built on the modern Pebble SDK, pared back toward a focused "Slides of Time"
 * look: four columns of scrambled digits with the current time highlighted
 * in a red bar. Targets the Pebble Time 2 (emery, 200x228) and Pebble Round 2
 * (gabbro, 260x260 round); the layout is tuned to those two displays.
 *
 * The two rows flanking the time split into left/right 2-digit fields, each
 * configurable (Clay) to show the day, month, ISO week number, battery %,
 * temperature, rain risk/amount, or random digits. The left fields also offer
 * "wide" 4-digit values (year, step count) that fill the whole row, disabling
 * that row's right field. Weather comes from PebbleKit JS (Open-Meteo).
 **/
#include <pebble.h>
#include <stdlib.h>

// Digit-column geometry, tuned for system LECO 60 on emery (200x228).
// DIGIT_ROW_H is the vertical step between stacked digits (~ font line height).
// DIGIT_CENTER_OFF nudges the selected digit to sit centred in the time bar.
// TIME_BAR_* size the coloured AM/PM highlight bar.
#define DIGIT_ROW_H      60
#define DIGIT_CENTER_OFF 40
// Faux-bold: horizontal offset (px) of the duplicated digit copy.
#define BOLD_OFFSET      2
#define TIME_BAR_HALF    30
#define TIME_BAR_H       (TIME_BAR_HALF * 2)
// Space around the block behind a temperature field.
#define TEMP_BLOCK_GAP_X 2
#define TEMP_BLOCK_GAP_Y 4
// Round displays: the digit columns keep emery's 200px width, centred, so the
// rows above and below the time stay inside the circle.
#define ROUND_DIGITS_W   200

// Field content types (must match the "value" strings in src/pkjs/config.js).
// Most fields are one half (two digits) of the row above/below the time.
// FIELD_YEAR and FIELD_STEPS are "wide": they fill all four columns of their
// row and are offered only on the left fields (the right field is then ignored
// and disabled in the config UI).
#define FIELD_RANDOM  0
#define FIELD_DAY     1
#define FIELD_MONTH   2
#define FIELD_WEEK    3
#define FIELD_BATTERY 4
#define FIELD_YEAR    5   // wide (4 digits)
#define FIELD_STEPS   6   // wide (4 digits)
#define FIELD_TEMP       7   // weather temperature (°C or °F), from PebbleKit JS
#define FIELD_PRECIP_PCT 8   // rain risk over next 12h (%), from PebbleKit JS
#define FIELD_PRECIP_MM  9   // rain amount over next 12h (mm), from PebbleKit JS

// Sentinel value PebbleKit JS sends for a weather field when the fetch fails;
// such a field renders as "EE" (the LECO font has letters, not just digits).
#define WEATHER_ERR   999
// change_digit marker: draw the letter 'E' instead of a 0-9 digit.
#define GLYPH_E       14

// Digit weight options (must match "value" strings in src/pkjs/config.js).
#define WEIGHT_NORMAL 0
#define WEIGHT_FAUX   1
#define WEIGHT_BOLD   2

// Temperature style options (must match "value" strings in src/pkjs/config.js).
#define TEMP_STYLE_NORMAL 0   // white digits, like every other field
#define TEMP_STYLE_BLOCK  1   // on a block in the bar colour
#define TEMP_STYLE_DIGITS 2   // digits in the bar colour

// Below this battery %, low-power mode (s_lp_anim) skips the digit-roll
// animation so the CPU isn't woken ~1s each minute just to animate.
#define LOW_POWER_BATT_PCT 15

// Persistent storage keys for config.
#define PERSIST_TL     1
#define PERSIST_TR     2
#define PERSIST_BL     3
#define PERSIST_BR     4
#define PERSIST_BT     5
#define PERSIST_WEIGHT 6
#define PERSIST_TEMP       7
#define PERSIST_PRECIP_PCT 8
#define PERSIST_TNBLUE     9
#define PERSIST_PRECIP_MM  10
#define PERSIST_OTL    11   // outer top left
#define PERSIST_OTR    12   // outer top right
#define PERSIST_OBL    13   // outer bottom left
#define PERSIST_OBR    14   // outer bottom right
#define PERSIST_DISABLE_ANIM 15   // disable digit-roll animation entirely
#define PERSIST_LP_ANIM      16   // disable digit-roll animation at low battery
#define PERSIST_BAR_COLOR    17   // highlight bar colour, 0xRRGGBB
#define PERSIST_TEMP_STYLE   18   // how a temperature field stands out

Window *my_window;
Layer *time_box_layer;
Layer *weather_layer;

// Drag state (touch): true while a finger drag owns the ribbon positions, so
// display_time()'s roll animations are deferred until release. Declared here
// because handle_minute_tick() (above the drag code) reads them.
static bool s_dragging = false;
static bool s_update_pending = false;  // a display_time() was deferred during a drag
static bool s_suppress_roll = false;   // set_digit updates targets but skips its roll animation
TextLayer *text_layer[4];
PropertyAnimation *animations[4] = {0};
GRect to_rect[4];
// Faux-bold: a second copy of each column drawn 1px to the right, giving a
// weight between the system LECO 60 regular and bold faces.
TextLayer *text_layer_b[4];
PropertyAnimation *animations_b[4] = {0};
GRect to_rect_b[4];
int center;

char digits[4][40], digitsBkup[4][40];
int offsets[4][10];
int order[4][10];

// Config state: the configurable half-rows flanking the time. The "outer"
// rows (line 2 above, line 6 below) sit one row further out than the top/
// bottom rows and are revealed by dragging.
static int  s_outer_top_left     = FIELD_WEEK;
static int  s_outer_top_right    = FIELD_BATTERY;
static int  s_top_left     = FIELD_DAY;
static int  s_top_right    = FIELD_MONTH;
static int  s_bottom_left  = FIELD_YEAR;    // wide: fills the whole bottom row
static int  s_bottom_right = FIELD_RANDOM;  // ignored while bottom-left is wide
static int  s_outer_bottom_left  = FIELD_STEPS;   // wide: fills the whole row
static int  s_outer_bottom_right = FIELD_RANDOM;  // ignored while left is wide
static bool s_bt_invert    = true;
static bool s_connected    = true;
static int  s_weight       = WEIGHT_FAUX;
// Power: skip the per-minute digit-roll animation to avoid waking the CPU for
// ~1s each minute. s_disable_anim removes it always; s_lp_anim removes it only
// while the battery is at/below LOW_POWER_BATT_PCT.
static bool s_disable_anim = false;
static bool s_lp_anim      = true;
static int32_t s_bar_hex   = 0xFF0000;  // highlight bar colour (red)

// Latest weather from PebbleKit JS (-1 = not yet received -> shows random).
static bool s_have_temp      = false;
static int  s_weather_temp   = 0;    // in the unit chosen on the phone (signed)
static int  s_precip_pct     = -1;   // rain risk over next 12h, %
static int  s_precip_mm      = -1;   // rain amount over next 12h, mm
static bool s_temp_neg_blue  = true; // colour sub-zero temperatures blue
static int  s_temp_style     = TEMP_STYLE_NORMAL;

//forward declaration
void display_time(struct tm* tick_time);
void fill_digits(int i);
void fill_offsets(int i);
void fill_order(int i);
static void apply_colors(void);
static void apply_weight(void);
static bool field_is_wide(int type);

// The horizontal span the four digit columns share.
static GRect digits_area(GRect bounds) {
#if PBL_ROUND
    return GRect(bounds.origin.x + (bounds.size.w - ROUND_DIGITS_W) / 2, bounds.origin.y,
                 ROUND_DIGITS_W, bounds.size.h);
#else
    return bounds;
#endif
}

// Current background colour (inverted while the phone connection is lost).
static GColor current_bg(void) {
    return (s_bt_invert && !s_connected) ? GColorWhite : GColorBlack;
}

// True when the digit-roll animation should be skipped: the user disabled it
// outright, or low-power mode is on and the battery is at/below the threshold.
// Evaluated per set_digit; a plain battery peek, no subscription.
static bool rolls_disabled(void) {
    if (s_disable_anim) return true;
    if (s_lp_anim &&
        battery_state_service_peek().charge_percent <= LOW_POWER_BATT_PCT) {
        return true;
    }
    return false;
}

//
// Highlight bar for the current time row.
//
// True when the shown temperature is marked blue for being below zero.
static bool temp_is_blue(void) {
    return s_temp_neg_blue && s_have_temp && s_weather_temp < 0;
}

// The half-row of two digits; row_off is the row's whole-row offset from the
// time in DIGIT_ROW_H units: -1 top, +1 bottom, -2 outer top, +2 outer bottom.
static GRect half_row_rect(GRect bounds, bool left, int row_off) {
    GRect area = digits_area(bounds);
    int w = area.size.w / 2;
    return GRect(area.origin.x + (left ? 0 : w),
                 bounds.size.h / 2 - DIGIT_ROW_H / 2 + row_off * DIGIT_ROW_H, w, DIGIT_ROW_H);
}

// Draws one temperature half-row.
typedef void (*TempHalfDraw)(GContext *ctx, GRect bounds, bool left, int row_off);

// Call draw for a row's temperature half(s). A wide left field fills the whole
// row (its right half is disabled and never shows temperature), matching the
// override compute_row() applies when it lays the row's digits down.
static void draw_temp_row(GContext *ctx, GRect bounds, int left, int right, int row_off,
                          TempHalfDraw draw) {
    if (field_is_wide(left)) return;
    if (left  == FIELD_TEMP) draw(ctx, bounds, true,  row_off);
    if (right == FIELD_TEMP) draw(ctx, bounds, false, row_off);
}

static void draw_temp_rows(GContext *ctx, GRect bounds, TempHalfDraw draw) {
    draw_temp_row(ctx, bounds, s_outer_top_left,    s_outer_top_right,    -2, draw);
    draw_temp_row(ctx, bounds, s_top_left,          s_top_right,          -1, draw);
    draw_temp_row(ctx, bounds, s_bottom_left,       s_bottom_right,        1, draw);
    draw_temp_row(ctx, bounds, s_outer_bottom_left, s_outer_bottom_right,  2, draw);
}

// A block behind the temperature, inset so it stays apart from the time bar.
static void draw_temp_block(GContext *ctx, GRect bounds, bool left, int row_off) {
    GRect r = half_row_rect(bounds, left, row_off);
    r = grect_inset(r, GEdgeInsets(TEMP_BLOCK_GAP_Y, TEMP_BLOCK_GAP_X));
    graphics_context_set_fill_color(ctx, temp_is_blue() ? GColorBlue : GColorFromHEX(s_bar_hex));
    graphics_fill_rect(ctx, r, 0, GCornerNone);
}

void time_box_layer_update_proc(Layer *layer, GContext *ctx) {
    GRect bounds = layer_get_bounds(layer);
    GPoint c = grect_center_point(&bounds);
    GRect r = GRect(bounds.origin.x, c.y - TIME_BAR_HALF, bounds.size.w, TIME_BAR_H);

    graphics_context_set_fill_color(ctx, GColorFromHEX(s_bar_hex));
    graphics_fill_rect(ctx, r, 0, GCornerNone);

    if (s_temp_style == TEMP_STYLE_BLOCK && s_have_temp) {
        draw_temp_rows(ctx, bounds, draw_temp_block);
    }
}

// True when the overlay paints the temperature digits: in the bar colour, or
// blue below zero. (On a block they stay white and the block turns blue.)
static bool temp_digits_colored(void) {
    if (!s_have_temp || s_temp_style == TEMP_STYLE_BLOCK) return false;
    return s_temp_style == TEMP_STYLE_DIGITS || temp_is_blue();
}

// Redraw one temperature half-row in colour, covering the white sliding digits.
static void draw_temp_digits(GContext *ctx, GRect bounds, bool left, int row_off) {
    GRect r = half_row_rect(bounds, left, row_off);

    graphics_context_set_fill_color(ctx, current_bg());
    graphics_fill_rect(ctx, r, 0, GCornerNone);

    char txt[3] = "EE";
    if (s_weather_temp != WEATHER_ERR) {
        int v = s_weather_temp < 0 ? -s_weather_temp : s_weather_temp;
        if (v > 99) v = 99;
        snprintf(txt, sizeof(txt), "%02d", v);
    }

    const char *key = (s_weight == WEIGHT_BOLD)
        ? FONT_KEY_LECO_60_BOLD_NUMBERS_AM_PM
        : FONT_KEY_LECO_60_NUMBERS_AM_PM;
    GFont font = fonts_get_system_font(key);
    graphics_context_set_text_color(ctx, temp_is_blue() ? GColorBlue : GColorFromHEX(s_bar_hex));

    // Each digit is centred in its own column, where the white one is.
    int colw = r.size.w / 2;
    for (int i = 0; i < 2; ++i) {
        char digit[2] = { txt[i], '\0' };
        GRect d = GRect(r.origin.x + i * colw,
                        bounds.size.h / 2 - DIGIT_CENTER_OFF + row_off * DIGIT_ROW_H,
                        colw, DIGIT_ROW_H + DIGIT_CENTER_OFF / 2);
        graphics_draw_text(ctx, digit, font, d, GTextOverflowModeFill, GTextAlignmentCenter, NULL);
        if (s_weight == WEIGHT_FAUX) {
            d.origin.x += BOLD_OFFSET;
            graphics_draw_text(ctx, digit, font, d, GTextOverflowModeFill, GTextAlignmentCenter, NULL);
        }
    }
}

//
// Overlay that recolours temperature fields: in the bar colour if chosen, and
// blue below zero (the LECO font has no minus glyph, so blue is the sign
// indicator).
//
void weather_layer_update_proc(Layer *layer, GContext *ctx) {
    if (!temp_digits_colored()) return;
    draw_temp_rows(ctx, layer_get_bounds(layer), draw_temp_digits);
}

// Write char c at line position p (even index) in a column, keeping the
// wrap-around mirror (top/bottom 4 pad rows) in sync. The ribbon is periodic
// mod 10 rows (20 chars): pad rows 0-3 duplicate core rows 10-13, and pad rows
// 14-17 duplicate core rows 4-7.
static void put_char(int col, int p, char c)
{
    if (p < 0 || p > 35) return;
    digits[col][p] = c;
    if (p < 8) {
        digits[col][p + 20] = c;
    } else if (p >= 28) {
        digits[col][p - 20] = c;
    }
}

//overwrites 'digits' with our desired digit (num) in the row above/below the
//time. num == -1 leaves the scrambled digit in place, so that cell just shows
//a random digit (never blank).
void change_digit(int col, int ref, int num, int off)
{
    if (num < 0) return;
    int p = (order[col][ref] * 2) + 8 + off;
    put_char(col, p, (num == GLYPH_E) ? 'E' : ('0' + num));
}

/**
 * Change the digit in given column, and animate the column by rolling
 * the newly selected digit into position (centre row).
 **/
void set_digit(int col, int num) {
    Layer *layer = text_layer_get_layer(text_layer[col]);
    Layer *layer_b = text_layer_get_layer(text_layer_b[col]);

    GRect cur = layer_get_frame(layer);
    to_rect[col] = cur;
    to_rect[col].origin.y = (offsets[col][num] * -DIGIT_ROW_H) + center - DIGIT_CENTER_OFF;

    // Bold shadow tracks the main column, offset in x.
    to_rect_b[col] = to_rect[col];
    to_rect_b[col].origin.x += BOLD_OFFSET;

    if (animations[col])
    {
        property_animation_destroy(animations[col]);
        animations[col] = NULL;
    }
    if (animations_b[col])
    {
        property_animation_destroy(animations_b[col]);
        animations_b[col] = NULL;
    }

    // On drag release the caller only wants the settled targets refreshed; the
    // unified spring-back animates the ribbons, so skip the 1000ms roll here.
    if (s_suppress_roll) return;

    // Low-power / animation-off: jump straight to the settled position instead
    // of scheduling the 1s roll, so a minute tick is a single redraw rather than
    // ~1s of CPU wake. layer_set_frame marks the layers dirty for us.
    if (rolls_disabled()) {
        layer_set_frame(layer, to_rect[col]);
        layer_set_frame(layer_b, to_rect_b[col]);
        return;
    }

    // Nothing to roll if the column already sits on this digit (the common case
    // on a minute tick where only one or two columns change). Still mark the
    // layers dirty so a changed peripheral row in this column (battery, weather)
    // repaints from the mutated ribbon buffer, as the roll's redraw used to.
    if (cur.origin.y == to_rect[col].origin.y) {
        layer_mark_dirty(layer);
        layer_mark_dirty(layer_b);
        return;
    }

    animations[col] = property_animation_create_layer_frame(layer, NULL, &to_rect[col]);
    animation_set_duration((Animation*) animations[col], 1000);
    animation_schedule((Animation*) animations[col]);

    animations_b[col] = property_animation_create_layer_frame(layer_b, NULL, &to_rect_b[col]);
    animation_set_duration((Animation*) animations_b[col], 1000);
    animation_schedule((Animation*) animations_b[col]);
}

/**
 * Change the digits in given column. Each num is a digit (or -1 to leave the
 * scrambled digit) placed a whole number of rows from the centred time digit:
 * outer rows (line 2/6) sit two rows out, the top/bottom rows one row out.
 * @param col column to change.
 * @param numTime one of the hhmm (time) digits.
 * @param numOTop digit for the outer top row (line 2), two rows above the time.
 * @param numTop  digit for the top row (line 3), one row above the time.
 * @param numBtm  digit for the bottom row (line 5), one row below the time.
 * @param numOBtm digit for the outer bottom row (line 6), two rows below.
 **/
void change_digits(int col, int numTime, int numOTop, int numTop, int numBtm, int numOBtm)
{
    change_digit(col, numTime, numOTop, -4);
    change_digit(col, numTime, numTop,  -2);
    change_digit(col, numTime, numBtm,   2);
    change_digit(col, numTime, numOBtm,  4);
    set_digit(col, numTime);
}

// Number of ISO 8601 weeks in a year (52 or 53). A year has 53 weeks iff its
// Dec 31 is a Thursday, or the previous year's Dec 31 is a Wednesday; p(y) =
// (y + y/4 - y/100 + y/400) mod 7 is the weekday of Dec 31 (Thu == 4).
static int weeks_in_year(int y) {
    int p  = (y + y/4 - y/100 + y/400) % 7;
    int p1 = ((y - 1) + (y - 1)/4 - (y - 1)/100 + (y - 1)/400) % 7;
    return (p == 4 || p1 == 3) ? 53 : 52;
}

// ISO 8601 week number (1..53).
static int iso_week(struct tm *t) {
    int year = t->tm_year + 1900;
    int dayOfYear = t->tm_yday + 1;                 // tm_yday is 0-based
    int wday = (t->tm_wday == 0) ? 7 : t->tm_wday;  // Mon=1..Sun=7
    int week = (dayOfYear - wday + 10) / 7;
    if (week < 1) {
        return weeks_in_year(year - 1);   // last week (52 or 53) of the previous year
    }
    if (week > weeks_in_year(year)) {
        return 1;                         // early days of next year's week 1
    }
    return week;
}

static bool field_is_wide(int type) {
    return type == FIELD_YEAR || type == FIELD_STEPS;
}

// Produce the two digits (tens, ones) for one half-row field.
// FIELD_RANDOM (or anything unrecognised) leaves both cells scrambled (-1).
static void compute_half(int type, struct tm *t, int *two) {
    int v;
    switch (type) {
        case FIELD_DAY:     v = t->tm_mday;    break;
        case FIELD_MONTH:   v = t->tm_mon + 1; break;
        case FIELD_WEEK:    v = iso_week(t);   break;
        case FIELD_BATTERY:
            v = battery_state_service_peek().charge_percent;
            if (v > 99) v = 99;                   // 100 -> 99 so it fits 2 digits
            break;
        case FIELD_TEMP:
            if (!s_have_temp) { two[0] = -1; two[1] = -1; return; }
            if (s_weather_temp == WEATHER_ERR) { two[0] = GLYPH_E; two[1] = GLYPH_E; return; }
            v = s_weather_temp < 0 ? -s_weather_temp : s_weather_temp;
            if (v > 99) v = 99;                   // no sign glyph; sub-zero is shown blue
            break;
        case FIELD_PRECIP_PCT:
            if (s_precip_pct < 0) { two[0] = -1; two[1] = -1; return; }
            if (s_precip_pct == WEATHER_ERR) { two[0] = GLYPH_E; two[1] = GLYPH_E; return; }
            v = s_precip_pct;
            if (v > 99) v = 99;
            break;
        case FIELD_PRECIP_MM:
            if (s_precip_mm < 0) { two[0] = -1; two[1] = -1; return; }
            if (s_precip_mm == WEATHER_ERR) { two[0] = GLYPH_E; two[1] = GLYPH_E; return; }
            v = s_precip_mm;
            if (v > 99) v = 99;
            break;
        default:                                  // FIELD_RANDOM
            two[0] = -1; two[1] = -1;
            return;
    }
    two[0] = v / 10;
    two[1] = v % 10;
}

// Produce all four digits for a wide field (year or step count), filling the
// whole row. Steps are zero-padded to four digits (capped at 9999).
static void compute_wide(int type, struct tm *t, int *cols) {
    int v;
    if (type == FIELD_STEPS) {
        v = (int)health_service_sum_today(HealthMetricStepCount);
        if (v > 9999) v = 9999;
    } else {                                      // FIELD_YEAR
        v = t->tm_year + 1900;
    }
    cols[0] = (v / 1000) % 10;
    cols[1] = (v / 100) % 10;
    cols[2] = (v / 10) % 10;
    cols[3] = v % 10;
}

// Fill a row's four columns from its left/right field config. A wide left
// field takes the whole row and the right field is ignored.
static void compute_row(int left, int right, struct tm *t, int *cols) {
    if (field_is_wide(left)) {
        compute_wide(left, t, cols);
        return;
    }
    int lh[2], rh[2];
    compute_half(left, t, lh);
    compute_half(right, t, rh);
    cols[0] = lh[0]; cols[1] = lh[1];
    cols[2] = rh[0]; cols[3] = rh[1];
}

void display_time(struct tm* tick_time) {
    int h = tick_time->tm_hour;
    if (!clock_is_24h_style()) h = (h + 11) % 12 + 1;   // 12h clock: 12, 1..11
    int m = tick_time->tm_min;

    if (m == 0)
    {
        //re-scramble each column hourly (new random digit order + backup)
        for (int i = 0; i < 4; ++i)
        {
            fill_order(i);
            fill_offsets(i);
            fill_digits(i);
        }
        memcpy(digitsBkup, digits, sizeof(digits));
    }

    //restore digits:
    memcpy(digits, digitsBkup, sizeof(digits));

    int otop[4], top[4], btm[4], obtm[4];
    compute_row(s_outer_top_left,    s_outer_top_right,    tick_time, otop);
    compute_row(s_top_left,          s_top_right,          tick_time, top);
    compute_row(s_bottom_left,       s_bottom_right,       tick_time, btm);
    compute_row(s_outer_bottom_left, s_outer_bottom_right, tick_time, obtm);

    change_digits(0, h/10, otop[0], top[0], btm[0], obtm[0]);
    change_digits(1, h%10, otop[1], top[1], btm[1], obtm[1]);
    change_digits(2, m/10, otop[2], top[2], btm[2], obtm[2]);
    change_digits(3, m%10, otop[3], top[3], btm[3], obtm[3]);

    // The overlay only paints for a coloured temperature; skip its dirty
    // in the common case. (The digit columns dirtied above already force a
    // full-tree redraw, so the overlay's update proc still runs when needed.)
    if (weather_layer && temp_digits_colored()) {
        layer_mark_dirty(weather_layer);
    }
}

void handle_minute_tick(struct tm* tick_time, TimeUnits units_changed) {
    // Defer while dragging: set_digit()'s roll animation would fight the drag's
    // manual frame positioning. drag_end() applies the pending update on release.
    if (s_dragging) { s_update_pending = true; return; }
    display_time(tick_time);
}

/**
 * Write column i's digit ribbon: the 10 shuffled digits 0-9 occupy rows 4-13,
 * with a 4-row wrap pad at each end (rows 0-3 duplicate rows 10-13, rows 14-17
 * duplicate rows 4-7) so a roll or drag never exposes a blank.
 **/
void fill_digits(int i) {
    for (int n=0; n<10; ++n) {
        int p = (order[i][n] * 2) + 8;   // core digits occupy rows 4..13
        digits[i][p] = '0' + n;
        digits[i][p+1] = '\n';

        // Duplicate into the 4-row pads so a drag always reveals real digits:
        // core rows 4..7 -> pad rows 14..17; core rows 10..13 -> pad rows 0..3.
        if (p < 16) {
            digits[i][p+20] = '0' + n;
            digits[i][p+20+1] = '\n';
        } else if(p >= 20) {
            digits[i][p-20] = '0' + n;
            digits[i][p-20+1] = '\n';
        }
    }

    digits[i][36] = '\0';
}

void fill_offsets(int i) {
    for(int n=0; n<10; ++n) {
        offsets[i][n] = order[i][n] + 4;
    }
}

//fill given column i with digits 0 - 9 at random locations
void fill_order(int i) {
    //fill col with digits 0-9
    for(int n=0; n<10; ++n) {
        order[i][n] = n;
    }

    //Fisher-Yates shuffle
    for(int n=9; n>0; --n) {
        int k = rand() % (n + 1);
        int tmp = order[i][n];
        order[i][n] = order[i][k];
        order[i][k] = tmp;
    }
}

// Apply (or remove) the disconnected-state colour inversion.
static void apply_colors(void) {
    bool invert = s_bt_invert && !s_connected;
    GColor fg = invert ? GColorBlack : GColorWhite;

    window_set_background_color(my_window, current_bg());
    for (int i = 0; i < 4; ++i) {
        text_layer_set_text_color(text_layer[i], fg);
        text_layer_set_text_color(text_layer_b[i], fg);
    }
    layer_mark_dirty(time_box_layer);
    if (weather_layer) layer_mark_dirty(weather_layer);
}

// Apply the selected digit weight: Normal/Bold use a single column in the
// matching system face; Faux-bold draws the regular face twice (the shadow
// column offset by BOLD_OFFSET) for a weight in between.
static void apply_weight(void) {
    const char *main_key = (s_weight == WEIGHT_BOLD)
        ? FONT_KEY_LECO_60_BOLD_NUMBERS_AM_PM
        : FONT_KEY_LECO_60_NUMBERS_AM_PM;
    GFont main_font = fonts_get_system_font(main_key);
    bool show_shadow = (s_weight == WEIGHT_FAUX);

    for (int i = 0; i < 4; ++i) {
        text_layer_set_font(text_layer[i], main_font);
        layer_set_hidden(text_layer_get_layer(text_layer_b[i]), !show_shadow);
    }
}

static void bt_handler(bool connected) {
    s_connected = connected;
    apply_colors();
}

// --- Drag-to-reveal (touch) ----------------------------------------------
// Compiled in only for watchapp builds (ENABLE_TOUCH, set by the wscript when
// package.json has "watchface": false). Touch is delivered to watchapps only,
// and gating the code out of watchface builds keeps the touch sensor untouched
// there. The s_dragging / s_update_pending / s_suppress_roll flags above stay
// defined in both modes (as always-false) so the shared render code compiles.
//
// Each column is a tall ribbon of stacked digits, normally settled so the
// selected digit sits in the time bar. A vertical drag shifts all four
// ribbons together (clamped to one row of travel) so the rows clipped just
// above/below the visible three peek into view; releasing springs them back.
#ifdef ENABLE_TOUCH
#define DRAG_REVEAL_MAX  DIGIT_ROW_H   // furthest the ribbons travel (px)
#define DRAG_SPRINGBACK_MS 250

static int16_t s_drag_start_y = 0;
static int16_t s_drag_base_y[4] = {0};   // frame origin.y per column at touchdown
static int16_t s_band_base_y  = 0;       // time bar frame origin.y at touchdown
static GRect   s_band_home;              // time bar's settled frame (set at init)
static PropertyAnimation *s_band_anim = NULL;
static int16_t s_weather_base_y = 0;     // temperature overlay frame origin.y at touchdown
static GRect   s_weather_home;           // overlay's settled frame (set at init)
static PropertyAnimation *s_weather_anim = NULL;

// Offset every ribbon (main + bold shadow), the time bar, and the temperature
// overlay from their captured base positions, so the highlighted digit (and any
// coloured temperature painted over it) stays aligned under the bar.
static void drag_apply(int16_t dy) {
    for (int i = 0; i < 4; ++i) {
        Layer *l  = text_layer_get_layer(text_layer[i]);
        Layer *lb = text_layer_get_layer(text_layer_b[i]);
        GRect f = layer_get_frame(l);
        f.origin.y = s_drag_base_y[i] + dy;
        layer_set_frame(l, f);
        f.origin.x += BOLD_OFFSET;
        layer_set_frame(lb, f);
    }
    GRect bf = layer_get_frame(time_box_layer);
    bf.origin.y = s_band_base_y + dy;
    layer_set_frame(time_box_layer, bf);

    GRect wf = layer_get_frame(weather_layer);
    wf.origin.y = s_weather_base_y + dy;
    layer_set_frame(weather_layer, wf);
}

// Take ownership of the ribbons: freeze any in-flight roll and remember where
// each column currently sits so the drag is measured from there.
static void drag_begin(int16_t y) {
    s_dragging = true;
    s_drag_start_y = y;
    for (int i = 0; i < 4; ++i) {
        if (animations[i])   animation_unschedule((Animation*) animations[i]);
        if (animations_b[i]) animation_unschedule((Animation*) animations_b[i]);
        s_drag_base_y[i] = layer_get_frame(text_layer_get_layer(text_layer[i])).origin.y;
    }
    if (s_band_anim) animation_unschedule((Animation*) s_band_anim);
    s_band_base_y = layer_get_frame(time_box_layer).origin.y;
    if (s_weather_anim) animation_unschedule((Animation*) s_weather_anim);
    s_weather_base_y = layer_get_frame(weather_layer).origin.y;
}

// Release: animate every ribbon back to its settled (to_rect) position.
static void drag_end(void) {
    if (!s_dragging) return;
    s_dragging = false;

    if (s_update_pending) {
        // A minute tick (or config/weather update) arrived during the drag.
        // Refresh the digit content and settled targets for the current time,
        // but suppress the roll so the spring-back below returns the ribbons and
        // the bar together in one motion (rather than a slow roll racing a fast
        // bar spring, which made the bar look like the only thing being held).
        s_update_pending = false;
        s_suppress_roll = true;
        time_t now = time(NULL);
        display_time(localtime(&now));
        s_suppress_roll = false;
    }

    // Spring every ribbon (main + bold) and the bar back to their settled
    // positions together, at the same pace.
    for (int i = 0; i < 4; ++i) {
        Layer *l  = text_layer_get_layer(text_layer[i]);
        Layer *lb = text_layer_get_layer(text_layer_b[i]);
        if (animations[i])   { property_animation_destroy(animations[i]);   animations[i]   = NULL; }
        if (animations_b[i]) { property_animation_destroy(animations_b[i]); animations_b[i] = NULL; }

        animations[i] = property_animation_create_layer_frame(l, NULL, &to_rect[i]);
        animation_set_duration((Animation*) animations[i], DRAG_SPRINGBACK_MS);
        animation_schedule((Animation*) animations[i]);

        animations_b[i] = property_animation_create_layer_frame(lb, NULL, &to_rect_b[i]);
        animation_set_duration((Animation*) animations_b[i], DRAG_SPRINGBACK_MS);
        animation_schedule((Animation*) animations_b[i]);
    }
    if (s_band_anim) { property_animation_destroy(s_band_anim); s_band_anim = NULL; }
    s_band_anim = property_animation_create_layer_frame(time_box_layer, NULL, &s_band_home);
    animation_set_duration((Animation*) s_band_anim, DRAG_SPRINGBACK_MS);
    animation_schedule((Animation*) s_band_anim);

    if (s_weather_anim) { property_animation_destroy(s_weather_anim); s_weather_anim = NULL; }
    s_weather_anim = property_animation_create_layer_frame(weather_layer, NULL, &s_weather_home);
    animation_set_duration((Animation*) s_weather_anim, DRAG_SPRINGBACK_MS);
    animation_schedule((Animation*) s_weather_anim);
}

static void touch_handler(const TouchEvent *event, void *context) {
    switch (event->type) {
        case TouchEvent_Touchdown:
            drag_begin(event->y);
            break;
        case TouchEvent_PositionUpdate: {
            if (!s_dragging) break;
            int16_t dy = event->y - s_drag_start_y;
            if (dy >  DRAG_REVEAL_MAX) dy =  DRAG_REVEAL_MAX;
            if (dy < -DRAG_REVEAL_MAX) dy = -DRAG_REVEAL_MAX;
            drag_apply(dy);
            break;
        }
        case TouchEvent_Liftoff:
            drag_end();
            break;
    }
}
#endif // ENABLE_TOUCH

// Clay sends select values as strings and toggles as ints; normalise.
static int32_t tuple_int(Tuple *t) {
    switch (t->type) {
        case TUPLE_CSTRING:
            return atoi(t->value->cstring);
        case TUPLE_INT:
            if (t->length == 1) return t->value->int8;
            if (t->length == 2) return t->value->int16;
            return t->value->int32;
        case TUPLE_UINT:
            if (t->length == 1) return t->value->uint8;
            if (t->length == 2) return t->value->uint16;
            return t->value->uint32;
        default:
            return 0;
    }
}

static void inbox_received(DictionaryIterator *iter, void *context) {
    Tuple *t;

    t = dict_find(iter, MESSAGE_KEY_TOP_LEFT);
    if (t) { s_top_left = tuple_int(t); persist_write_int(PERSIST_TL, s_top_left); }

    t = dict_find(iter, MESSAGE_KEY_TOP_RIGHT);
    if (t) { s_top_right = tuple_int(t); persist_write_int(PERSIST_TR, s_top_right); }

    t = dict_find(iter, MESSAGE_KEY_BOTTOM_LEFT);
    if (t) { s_bottom_left = tuple_int(t); persist_write_int(PERSIST_BL, s_bottom_left); }

    t = dict_find(iter, MESSAGE_KEY_BOTTOM_RIGHT);
    if (t) { s_bottom_right = tuple_int(t); persist_write_int(PERSIST_BR, s_bottom_right); }

    t = dict_find(iter, MESSAGE_KEY_OUTER_TOP_LEFT);
    if (t) { s_outer_top_left = tuple_int(t); persist_write_int(PERSIST_OTL, s_outer_top_left); }

    t = dict_find(iter, MESSAGE_KEY_OUTER_TOP_RIGHT);
    if (t) { s_outer_top_right = tuple_int(t); persist_write_int(PERSIST_OTR, s_outer_top_right); }

    t = dict_find(iter, MESSAGE_KEY_OUTER_BOTTOM_LEFT);
    if (t) { s_outer_bottom_left = tuple_int(t); persist_write_int(PERSIST_OBL, s_outer_bottom_left); }

    t = dict_find(iter, MESSAGE_KEY_OUTER_BOTTOM_RIGHT);
    if (t) { s_outer_bottom_right = tuple_int(t); persist_write_int(PERSIST_OBR, s_outer_bottom_right); }

    t = dict_find(iter, MESSAGE_KEY_BT_INVERT);
    if (t) { s_bt_invert = (tuple_int(t) != 0); persist_write_bool(PERSIST_BT, s_bt_invert); }

    t = dict_find(iter, MESSAGE_KEY_FONT_WEIGHT);
    if (t) { s_weight = tuple_int(t); persist_write_int(PERSIST_WEIGHT, s_weight); }

    t = dict_find(iter, MESSAGE_KEY_WEATHER_TEMP);
    if (t) {
        s_weather_temp = tuple_int(t);
        s_have_temp = true;
        persist_write_int(PERSIST_TEMP, s_weather_temp);
    }

    t = dict_find(iter, MESSAGE_KEY_WEATHER_PRECIP_PCT);
    if (t) { s_precip_pct = tuple_int(t); persist_write_int(PERSIST_PRECIP_PCT, s_precip_pct); }

    t = dict_find(iter, MESSAGE_KEY_WEATHER_PRECIP_MM);
    if (t) { s_precip_mm = tuple_int(t); persist_write_int(PERSIST_PRECIP_MM, s_precip_mm); }

    t = dict_find(iter, MESSAGE_KEY_TEMP_NEG_BLUE);
    if (t) { s_temp_neg_blue = (tuple_int(t) != 0); persist_write_bool(PERSIST_TNBLUE, s_temp_neg_blue); }

    t = dict_find(iter, MESSAGE_KEY_TEMP_STYLE);
    if (t) { s_temp_style = tuple_int(t); persist_write_int(PERSIST_TEMP_STYLE, s_temp_style); }

    t = dict_find(iter, MESSAGE_KEY_DISABLE_ANIM);
    if (t) { s_disable_anim = (tuple_int(t) != 0); persist_write_bool(PERSIST_DISABLE_ANIM, s_disable_anim); }

    t = dict_find(iter, MESSAGE_KEY_LOW_POWER_ANIM);
    if (t) { s_lp_anim = (tuple_int(t) != 0); persist_write_bool(PERSIST_LP_ANIM, s_lp_anim); }

    t = dict_find(iter, MESSAGE_KEY_BAR_COLOR);
    if (t) { s_bar_hex = tuple_int(t); persist_write_int(PERSIST_BAR_COLOR, s_bar_hex); }

    apply_weight();
    apply_colors();
    if (s_dragging) {
        s_update_pending = true;   // defer the reflow; drag_end() will apply it
    } else {
        time_t now = time(NULL);
        display_time(localtime(&now));
    }
}

static void load_config(void) {
    if (persist_exists(PERSIST_TL))     s_top_left     = persist_read_int(PERSIST_TL);
    if (persist_exists(PERSIST_TR))     s_top_right    = persist_read_int(PERSIST_TR);
    if (persist_exists(PERSIST_BL))     s_bottom_left  = persist_read_int(PERSIST_BL);
    if (persist_exists(PERSIST_BR))     s_bottom_right = persist_read_int(PERSIST_BR);
#ifdef ENABLE_TOUCH
    if (persist_exists(PERSIST_OTL))    s_outer_top_left     = persist_read_int(PERSIST_OTL);
    if (persist_exists(PERSIST_OTR))    s_outer_top_right    = persist_read_int(PERSIST_OTR);
    if (persist_exists(PERSIST_OBL))    s_outer_bottom_left  = persist_read_int(PERSIST_OBL);
    if (persist_exists(PERSIST_OBR))    s_outer_bottom_right = persist_read_int(PERSIST_OBR);
#else
    // Watchface build: the outer rows can't be revealed (no drag) and are hidden
    // from the config UI, so force them to random. This ignores any value left
    // persisted by a prior watchapp build rather than showing a field the user
    // can no longer change (the config is left intact for a future touch build).
    s_outer_top_left = s_outer_top_right = FIELD_RANDOM;
    s_outer_bottom_left = s_outer_bottom_right = FIELD_RANDOM;
#endif
    if (persist_exists(PERSIST_BT))     s_bt_invert    = persist_read_bool(PERSIST_BT);
    if (persist_exists(PERSIST_WEIGHT)) s_weight       = persist_read_int(PERSIST_WEIGHT);
    if (persist_exists(PERSIST_TEMP))       { s_weather_temp = persist_read_int(PERSIST_TEMP); s_have_temp = true; }
    if (persist_exists(PERSIST_PRECIP_PCT)) s_precip_pct    = persist_read_int(PERSIST_PRECIP_PCT);
    if (persist_exists(PERSIST_PRECIP_MM))  s_precip_mm     = persist_read_int(PERSIST_PRECIP_MM);
    if (persist_exists(PERSIST_TNBLUE))     s_temp_neg_blue = persist_read_bool(PERSIST_TNBLUE);
    if (persist_exists(PERSIST_TEMP_STYLE))   s_temp_style   = persist_read_int(PERSIST_TEMP_STYLE);
    if (persist_exists(PERSIST_DISABLE_ANIM)) s_disable_anim = persist_read_bool(PERSIST_DISABLE_ANIM);
    if (persist_exists(PERSIST_LP_ANIM))      s_lp_anim      = persist_read_bool(PERSIST_LP_ANIM);
    if (persist_exists(PERSIST_BAR_COLOR))    s_bar_hex      = persist_read_int(PERSIST_BAR_COLOR);
}

//
//Window setup
//
void handle_init(void)
{
    load_config();

    my_window = window_create();
    window_stack_push(my_window, true);
    window_set_background_color(my_window, GColorBlack);

    Layer *root_layer = window_get_root_layer(my_window);
    GRect frame = layer_get_frame(root_layer);

    //Add coloured time row layer 1st so that it sits below the digit layers:
    time_box_layer = layer_create(frame);
    layer_set_update_proc(time_box_layer, time_box_layer_update_proc);
    layer_add_child(root_layer, time_box_layer);
#ifdef ENABLE_TOUCH
    s_band_home = frame;   // settled position the bar springs back to after a drag
#endif

    center = frame.size.h/2;

    srand(time(NULL));

    GRect area = digits_area(frame);

    for (int i = 0; i < 4; ++i)
    {
        fill_order(i);
        fill_offsets(i);
        fill_digits(i);

        // Height must comfortably hold all 18 stacked LECO-60 lines (~64px
        // each) or the text engine truncates the column with an ellipsis.
        GRect col = GRect(area.origin.x + i*area.size.w/4, 0, area.size.w/4, 1280);

        // Faux-bold shadow: same column shifted right, drawn below the
        // main copy. Added first so the crisp main glyphs sit on top.
        GRect col_b = col;
        col_b.origin.x += BOLD_OFFSET;
        text_layer_b[i] = text_layer_create(col_b);
        text_layer_set_text_color(text_layer_b[i], GColorWhite);
        text_layer_set_background_color(text_layer_b[i], GColorClear);
        text_layer_set_font(text_layer_b[i],
            fonts_get_system_font(FONT_KEY_LECO_60_NUMBERS_AM_PM));
        text_layer_set_text(text_layer_b[i], &digits[i][0]);
        text_layer_set_text_alignment(text_layer_b[i], GTextAlignmentCenter);
        text_layer_set_overflow_mode(text_layer_b[i], GTextOverflowModeFill);
        layer_add_child(root_layer, text_layer_get_layer(text_layer_b[i]));

        text_layer[i] = text_layer_create(col);
        text_layer_set_text_color(text_layer[i], GColorWhite);
        text_layer_set_background_color(text_layer[i], GColorClear);
        text_layer_set_font(text_layer[i],
            fonts_get_system_font(FONT_KEY_LECO_60_NUMBERS_AM_PM));
        text_layer_set_text(text_layer[i], &digits[i][0]);
        text_layer_set_text_alignment(text_layer[i], GTextAlignmentCenter);
        text_layer_set_overflow_mode(text_layer[i], GTextOverflowModeFill);
        layer_add_child(root_layer, text_layer_get_layer(text_layer[i]));
    }
    //backup the scrambled ribbons (all four columns now filled):
    memcpy(digitsBkup, digits, sizeof(digits));

    apply_weight();

    // Overlay (topmost) that recolours temperature fields.
    weather_layer = layer_create(frame);
    layer_set_update_proc(weather_layer, weather_layer_update_proc);
    layer_add_child(root_layer, weather_layer);
#ifdef ENABLE_TOUCH
    s_weather_home = frame;   // settled position the overlay springs back to after a drag
#endif

    // Phone (Bluetooth) connection state for colour inversion.
    s_connected = connection_service_peek_pebble_app_connection();
    connection_service_subscribe((ConnectionHandlers){
        .pebble_app_connection_handler = bt_handler
    });
    apply_colors();

#ifdef ENABLE_TOUCH
    // Drag-to-reveal (touch is delivered to watchapps only, not watchfaces).
    touch_service_subscribe(touch_handler, NULL);
#endif

    // Config message handling.
    app_message_register_inbox_received(inbox_received);
    app_message_open(256, 64);

    time_t now = time(NULL);
    struct tm *tick_time = localtime(&now);
    display_time(tick_time);

    tick_timer_service_subscribe(MINUTE_UNIT, &handle_minute_tick);
}

void handle_deinit(void)
{
    tick_timer_service_unsubscribe();
#ifdef ENABLE_TOUCH
    touch_service_unsubscribe();
#endif
    connection_service_unsubscribe();

    for (int i = 0; i < 4; ++i)
    {
        text_layer_destroy(text_layer[i]);
        text_layer_destroy(text_layer_b[i]);
        if (animations[i])
            property_animation_destroy(animations[i]);
        if (animations_b[i])
            property_animation_destroy(animations_b[i]);
    }
#ifdef ENABLE_TOUCH
    if (s_band_anim)    property_animation_destroy(s_band_anim);
    if (s_weather_anim) property_animation_destroy(s_weather_anim);
#endif
    layer_destroy(weather_layer);
    layer_destroy(time_box_layer);
    window_destroy(my_window);
}

int main(void) {
    handle_init();
    app_event_loop();
    handle_deinit();
}
