/**
 * Turing watch face.
 *
 * Sliding-digit engine adapted from Enigma+ by @neon
 *   (https://github.com/sdneon/Enigma-plus), derived from @chadheim's slider.
 * Targeted at the Pebble Time 2 (emery, 200x228) on the modern Pebble SDK,
 * pared back toward a focused "Slides of Time" look: four columns of scrambled
 * digits with the current time highlighted in a coloured (AM/PM) bar.
 *
 * The two rows flanking the time are configurable (Clay): each can show the
 * date, year, ISO week number, battery %, or step count.
 **/
#include <pebble.h>
#include <stdlib.h>

// Digit-column geometry, tuned for system LECO 60 on emery (200x228).
// DIGIT_ROW_H is the vertical step between stacked digits (~ font line height).
// DIGIT_CENTER_OFF nudges the selected digit to sit centred in the time bar.
// TIME_BAR_* size the coloured AM/PM highlight bar.
#define DIGIT_ROW_H      60
#define DIGIT_CENTER_OFF 40
#define TIME_BAR_HALF    34
#define TIME_BAR_H       (TIME_BAR_HALF * 2)

// Row content types (must match the "value" strings in src/pkjs/config.js).
#define ROW_OFF     0
#define ROW_DATE    1
#define ROW_YEAR    2
#define ROW_WEEK    3
#define ROW_BATTERY 4
#define ROW_STEPS   5

// Persistent storage keys for config.
#define PERSIST_TOP    1
#define PERSIST_BOTTOM 2
#define PERSIST_MMDD   3
#define PERSIST_BT     4

Window *my_window;
Layer *time_box_layer;
Layer *mask_layer;
TextLayer *text_layer[4];
PropertyAnimation *animations[4] = {0};
GRect to_rect[4];
int center;

char digits[4][32], digitsBkup[4][32];
int offsets[4][10];
int order[4][10];
bool m_bIsAm = false;

// Config state.
static int  s_top_row    = ROW_DATE;
static int  s_bottom_row = ROW_YEAR;
static bool s_mmdd       = false;
static bool s_bt_invert  = true;
static bool s_connected  = true;

// Cells (per column) that should render blank in the row above / below the
// time. The digit-only LECO font has no space glyph (blank lines collapse to
// zero height and wreck the column), so blanks are painted over instead.
static bool s_blank_top[4] = {0};
static bool s_blank_btm[4] = {0};

//forward declaration
void display_time(struct tm* tick_time);
void fill_digits(int i);
static void apply_colors(void);

// Current background colour (inverted while the phone connection is lost).
static GColor current_bg(void) {
    return (s_bt_invert && !s_connected) ? GColorWhite : GColorBlack;
}

//
// Highlight bar for the current time row (red: AM, blue: PM).
//
void time_box_layer_update_proc(Layer *layer, GContext *ctx) {
    GRect bounds = layer_get_bounds(layer);
    GPoint c = grect_center_point(&bounds);
    GRect r = GRect(bounds.origin.x, c.y - TIME_BAR_HALF, bounds.size.w, TIME_BAR_H);

    graphics_context_set_fill_color(ctx, m_bIsAm? GColorRed: GColorBlue);
    graphics_fill_rect(ctx, r, 0, GCornerNone);
}

//
// Paints background-coloured rectangles over the row cells that should be
// blank, hiding the scrambled digit left underneath. Drawn above the digit
// text layers. The above/below regions are everything outside the time bar.
//
void mask_layer_update_proc(Layer *layer, GContext *ctx) {
    GRect bounds = layer_get_bounds(layer);
    int colw = bounds.size.w / 4;
    int top_h = (bounds.size.h / 2) - TIME_BAR_HALF;            // 0 .. bar top
    int btm_y = (bounds.size.h / 2) + TIME_BAR_HALF;            // bar bottom ..
    int btm_h = bounds.size.h - btm_y;

    graphics_context_set_fill_color(ctx, current_bg());
    for (int i = 0; i < 4; ++i) {
        if (s_blank_top[i]) {
            graphics_fill_rect(ctx, GRect(i * colw, 0, colw, top_h), 0, GCornerNone);
        }
        if (s_blank_btm[i]) {
            graphics_fill_rect(ctx, GRect(i * colw, btm_y, colw, btm_h), 0, GCornerNone);
        }
    }
}

// Write char c at line position p (even index) in a column, keeping the
// wrap-around mirror (top/bottom 4 rows) in sync.
static void put_char(int col, int p, char c)
{
    if (p < 0 || p > 27) return;
    digits[col][p] = c;
    if (p < 8) {
        if (p + 20 <= 27) digits[col][p + 20] = c;
    } else if (p >= 20) {
        if (p - 20 >= 0) digits[col][p - 20] = c;
    }
}

//overwrites 'digits' with our desired digit (num) in the row above/below the
//time. num == -1 leaves the scrambled digit in place; the mask layer paints
//over it (a space glyph would collapse the line height).
void change_digit(int col, int ref, int num, int off)
{
    if (num < 0) return;
    int p = (order[col][ref] * 2) + 4 + off;
    put_char(col, p, '0' + num);
}

/**
 * Change the digit in given column, and animate the column by rolling
 * the newly selected digit into position (centre row).
 **/
void set_digit(int col, int num) {
    Layer *layer = text_layer_get_layer(text_layer[col]);

    to_rect[col] = layer_get_frame(layer);
    to_rect[col].origin.y = (offsets[col][num] * -DIGIT_ROW_H) + center - DIGIT_CENTER_OFF;

    if (animations[col])
    {
        property_animation_destroy(animations[col]);
        animations[col] = NULL;
    }

    animations[col] = property_animation_create_layer_frame(layer, NULL, &to_rect[col]);
    animation_set_duration((Animation*) animations[col], 1000);
    animation_schedule((Animation*) animations[col]);
}

/**
 * Change the digits in given column.
 * @param col column to change.
 * @param numTime one of the hhmm (time) digits.
 * @param numTop digit (or -1) shown in the row above the time.
 * @param numBtm digit (or -1) shown in the row below the time.
 **/
void change_digits(int col, int numTime, int numTop, int numBtm)
{
    change_digit(col, numTime, numTop, -2);
    change_digit(col, numTime, numBtm, 2);
    set_digit(col, numTime);
}

// ISO 8601 week number (1..53).
static int iso_week(struct tm *t) {
    int dayOfYear = t->tm_yday + 1;           // tm_yday is 0-based
    int wday = (t->tm_wday == 0) ? 7 : t->tm_wday; // Mon=1..Sun=7
    int week = (dayOfYear - wday + 10) / 7;
    if (week < 1) {
        week = 52;          // belongs to last week of the previous year
    } else if (week > 52) {
        // Week 53 only exists if Jan 1 (or Dec 31) is a Thursday; approximate
        // by checking whether this week's Thursday is still in the same year.
        int dec31 = (t->tm_year % 4 == 0 && (t->tm_year % 100 != 0 || (t->tm_year + 1900) % 400 == 0)) ? 366 : 365;
        if ((dayOfYear - wday) >= (dec31 - 3)) {
            week = 1;
        }
    }
    return week;
}

// Fill cols[4] (right-aligned) with the digits of a step count, blanking
// leading columns. Caps at 9999 (4 columns).
static void set_steps(int *cols, int value) {
    if (value > 9999) value = 9999;
    cols[3] = value % 10; value /= 10;
    cols[2] = value ? value % 10 : -1; value /= 10;
    cols[1] = value ? value % 10 : -1; value /= 10;
    cols[0] = value ? value % 10 : -1;
}

// Produce the four column digits for a configurable row (-1 = blank cell).
static void compute_row(int type, struct tm *t, int *cols) {
    for (int i = 0; i < 4; ++i) cols[i] = -1;

    switch (type) {
        case ROW_OFF:
            break;
        case ROW_DATE: {
            int day = t->tm_mday;
            int mon = t->tm_mon + 1;
            if (!s_mmdd) {
                cols[0] = day / 10; cols[1] = day % 10;
                cols[2] = mon / 10; cols[3] = mon % 10;
            } else {
                cols[0] = mon / 10; cols[1] = mon % 10;
                cols[2] = day / 10; cols[3] = day % 10;
            }
            break;
        }
        case ROW_YEAR: {
            int y = t->tm_year + 1900;
            cols[0] = y / 1000;
            cols[1] = (y / 100) % 10;
            cols[2] = (y / 10) % 10;
            cols[3] = y % 10;
            break;
        }
        case ROW_WEEK: {
            int w = iso_week(t);
            cols[2] = w / 10; cols[3] = w % 10;   // always 2 digits
            break;
        }
        case ROW_BATTERY: {
            int b = battery_state_service_peek().charge_percent;
            if (b > 99) b = 99;                   // 100 -> 99 so it fits 2 digits
            cols[2] = b / 10; cols[3] = b % 10;   // always 2 digits
            break;
        }
        case ROW_STEPS: {
            int s = (int)health_service_sum_today(HealthMetricStepCount);
            set_steps(cols, s);
            break;
        }
    }
}

void display_time(struct tm* tick_time) {
    int h = tick_time->tm_hour;
    int m = tick_time->tm_min;

    if (m == 0)
    {
        //reset digits hourly (re-scramble each column)
        for (int i = 0; i < 4; ++i)
        {
            fill_digits(i);
        }
    }

    m_bIsAm = (h < 12);

    // If watch is in 12hour mode
    if (!clock_is_24h_style()) {
        if (h == 0) { //Midnight to 1am
            h = 12;
        } else if (h > 12) { //1pm to 11:59pm
            h -= 12;
        }
    }

    //restore digits:
    memcpy(digits, digitsBkup, (4*32));

    int top[4], btm[4];
    compute_row(s_top_row, tick_time, top);
    compute_row(s_bottom_row, tick_time, btm);

    for (int i = 0; i < 4; ++i) {
        s_blank_top[i] = (top[i] < 0);
        s_blank_btm[i] = (btm[i] < 0);
    }

    change_digits(0, h/10, top[0], btm[0]);
    change_digits(1, h%10, top[1], btm[1]);
    change_digits(2, m/10, top[2], btm[2]);
    change_digits(3, m%10, top[3], btm[3]);

    if (mask_layer) layer_mark_dirty(mask_layer);
}

void handle_minute_tick(struct tm* tick_time, TimeUnits units_changed) {
    display_time(tick_time);
}

/**
 * digits comprises 4 cols of 14 digits each.
 * In each column, digits in 1st 4 rows are the same as those in last 4 rows.
 **/
void fill_digits(int i) {
    for (int n=0; n<10; ++n) {
        int p = (order[i][n] * 2) + 4;
        digits[i][p] = '0' + n;
        digits[i][p+1] = '\n';

        //make digits in 1st 4 rows same as those in last 4 rows
        if (p < 8) {
            p += 20;
            digits[i][p] = '0' + n;
            digits[i][p+1] = '\n';
        } else if(p >= 20) {
            p -= 20;
            digits[i][p] = '0' + n;
            digits[i][p+1] = '\n';
        }
    }

    digits[i][28] = '\0';
}

void fill_offsets(int i) {
    for(int n=0; n<10; ++n) {
        offsets[i][n] = order[i][n] + 2;
    }
}

//fill given column i with digits 0 - 9 at random locations
void fill_order(int i) {
    //fill col with digits 0-9
    for(int n=0; n<10; ++n) {
        order[i][n] = n;
    }

    //randomly swap digits' locations
    for(int n=0; n<10; ++n) {
        int k = rand() % 10;
        if(n != k) {
            int tmp = order[i][k];
            order[i][k] = order[i][n];
            order[i][n] = tmp;
        }
    }
}

// Apply (or remove) the disconnected-state colour inversion.
static void apply_colors(void) {
    bool invert = s_bt_invert && !s_connected;
    GColor fg = invert ? GColorBlack : GColorWhite;

    window_set_background_color(my_window, current_bg());
    for (int i = 0; i < 4; ++i) {
        text_layer_set_text_color(text_layer[i], fg);
    }
    layer_mark_dirty(time_box_layer);
    if (mask_layer) layer_mark_dirty(mask_layer);
}

static void bt_handler(bool connected) {
    s_connected = connected;
    apply_colors();
}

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

    t = dict_find(iter, MESSAGE_KEY_TOP_ROW);
    if (t) { s_top_row = tuple_int(t); persist_write_int(PERSIST_TOP, s_top_row); }

    t = dict_find(iter, MESSAGE_KEY_BOTTOM_ROW);
    if (t) { s_bottom_row = tuple_int(t); persist_write_int(PERSIST_BOTTOM, s_bottom_row); }

    t = dict_find(iter, MESSAGE_KEY_DATE_FORMAT);
    if (t) { s_mmdd = (tuple_int(t) == 1); persist_write_bool(PERSIST_MMDD, s_mmdd); }

    t = dict_find(iter, MESSAGE_KEY_BT_INVERT);
    if (t) { s_bt_invert = (tuple_int(t) != 0); persist_write_bool(PERSIST_BT, s_bt_invert); }

    apply_colors();
    time_t now = time(NULL);
    display_time(localtime(&now));
}

static void load_config(void) {
    if (persist_exists(PERSIST_TOP))    s_top_row    = persist_read_int(PERSIST_TOP);
    if (persist_exists(PERSIST_BOTTOM)) s_bottom_row = persist_read_int(PERSIST_BOTTOM);
    if (persist_exists(PERSIST_MMDD))   s_mmdd       = persist_read_bool(PERSIST_MMDD);
    if (persist_exists(PERSIST_BT))     s_bt_invert  = persist_read_bool(PERSIST_BT);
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

    center = frame.size.h/2;

    srand(time(NULL));

    for (int i = 0; i < 4; ++i)
    {
        fill_order(i);
        fill_offsets(i);
        fill_digits(i);
        //backup digits:
        memcpy(digitsBkup, digits, (4*32));

        // Height must comfortably hold all 14 stacked LECO-60 lines (~64px
        // each) or the text engine truncates the column with an ellipsis.
        text_layer[i] = text_layer_create(GRect(i*frame.size.w/4, 0, frame.size.w/4, 1000));
        text_layer_set_text_color(text_layer[i], GColorWhite);
        text_layer_set_background_color(text_layer[i], GColorClear);
        text_layer_set_font(text_layer[i],
            fonts_get_system_font(FONT_KEY_LECO_60_NUMBERS_AM_PM));
        text_layer_set_text(text_layer[i], &digits[i][0]);
        text_layer_set_text_alignment(text_layer[i], GTextAlignmentCenter);
        text_layer_set_overflow_mode(text_layer[i], GTextOverflowModeFill);
        layer_add_child(root_layer, text_layer_get_layer(text_layer[i]));
    }

    // Mask layer sits above the digit columns to blank out unused cells.
    mask_layer = layer_create(frame);
    layer_set_update_proc(mask_layer, mask_layer_update_proc);
    layer_add_child(root_layer, mask_layer);

    // Phone (Bluetooth) connection state for colour inversion.
    s_connected = connection_service_peek_pebble_app_connection();
    connection_service_subscribe((ConnectionHandlers){
        .pebble_app_connection_handler = bt_handler
    });
    apply_colors();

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
    connection_service_unsubscribe();

    for (int i = 0; i < 4; ++i)
    {
        text_layer_destroy(text_layer[i]);
        if (animations[i])
            property_animation_destroy(animations[i]);
    }
    layer_destroy(mask_layer);
    layer_destroy(time_box_layer);
    window_destroy(my_window);
}

int main(void) {
    handle_init();
    app_event_loop();
    handle_deinit();
}
