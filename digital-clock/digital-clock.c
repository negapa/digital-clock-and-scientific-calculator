/*
 * Digital clock for the ATmega16 with an LM016L LCD. It continues the LCD clock of the lab
 * and uses the same circuit: the LCD on PORTA and two push buttons on INT0 (PD2) and INT1 (PD3).
 *
 * Timer1 counts the seconds, so the time stays right while the buttons are being handled.
 *
 * MODE button    goes through the settings: hours, minutes, day, month, year, alarm hours,
 *                alarm minutes, 12 or 24 hour format, and then back to the clock.
 * ADJUST button  adds one to the setting that is shown. On the clock it turns the alarm on or off.
 *
 * The alarm rings for one minute and any button stops it. A buzzer or an LED on PB0 can be added,
 * it beeps with the alarm.
 */
#include <alcd.h>
#include <mega16.h>
#include <io.h>
#include <stdlib.h>
#include <delay.h>

#define BUZZER 0                // PB0

// the setting that is shown, 0 is the clock itself
#define SET_NONE 0
#define SET_HOURS 1
#define SET_MINUTES 2
#define SET_DAY 3
#define SET_MONTH 4
#define SET_YEAR 5
#define SET_ALARM_HOURS 6
#define SET_ALARM_MINUTES 7
#define SET_FORMAT 8

unsigned char hours, minutes, seconds;
unsigned char day, month;
unsigned int year;
unsigned char alarm_hours, alarm_minutes;
unsigned char alarm_on, ringing, ring_seconds;
unsigned char format_12;        // 1 for the 12 hour format
unsigned char setting;

volatile unsigned char pending_seconds;         // counted by the timer, not added to the time yet
volatile unsigned char mode_pressed, adjust_pressed;

interrupt [TIM1_COMPA] void timer1_isr(void) {
    pending_seconds++;
}

interrupt [EXT_INT0] void mode_button_isr(void) {
    mode_pressed = 1;
}

interrupt [EXT_INT1] void adjust_button_isr(void) {
    adjust_pressed = 1;
}

/* ---- the date ---- */

unsigned char is_leap(unsigned int y) {
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

unsigned char days_in_month(void) {
    if (month == 2) {
        if (is_leap(year)) {
            return 29;
        }
        return 28;
    }
    if (month == 4 || month == 6 || month == 9 || month == 11) {
        return 30;
    }
    return 31;
}

/* the day of the week, 0 is Sunday (Zeller's congruence) */
unsigned char weekday(void) {
    unsigned int y = year;
    unsigned int m = month;
    unsigned int k, j, h;

    if (m < 3) {
        m = m + 12;
        y = y - 1;
    }
    k = y % 100;
    j = y / 100;
    h = (day + (13 * (m + 1)) / 5 + k + k / 4 + j / 4 + 5 * j) % 7;     // 0 is Saturday
    return (h + 6) % 7;
}

void next_day(void) {
    day++;
    if (day > days_in_month()) {
        day = 1;
        month++;
        if (month > 12) {
            month = 1;
            year++;
            if (year > 2099) {
                year = 2000;
            }
        }
    }
}

/* after the month or the year was changed, the day must still exist (31 Feb, 29 Feb) */
void fix_day(void) {
    if (day > days_in_month()) {
        day = days_in_month();
    }
}

/* ---- the time and the alarm ---- */

void stop_ring(void) {
    ringing = 0;
    PORTB &= ~(1 << BUZZER);
}

void count_second(void) {
    if (ringing) {
        ring_seconds++;
        if (ring_seconds == 60) {
            stop_ring();
        }
    }
    seconds++;
    if (seconds == 60) {
        seconds = 0;
        minutes++;
        if (minutes == 60) {
            minutes = 0;
            hours++;
            if (hours == 24) {
                hours = 0;
                next_day();
            }
        }
        if (alarm_on && hours == alarm_hours && minutes == alarm_minutes) {
            ringing = 1;
            ring_seconds = 0;
        }
    }
    // the buzzer beeps every second second
    if (ringing && seconds % 2 == 0) {
        PORTB |= (1 << BUZZER);
    } else {
        PORTB &= ~(1 << BUZZER);
    }
}

/* ---- the buttons ---- */

void press_mode(void) {
    if (ringing) {
        stop_ring();
        return;
    }
    setting++;
    if (setting > SET_FORMAT) {
        setting = SET_NONE;
    }
}

void press_adjust(void) {
    if (ringing) {
        stop_ring();
        return;
    }
    switch (setting) {
        case SET_NONE:
            alarm_on = !alarm_on;
            break;
        case SET_HOURS:
            hours++;
            if (hours == 24) {
                hours = 0;
            }
            seconds = 0;
            break;
        case SET_MINUTES:
            minutes++;
            if (minutes == 60) {
                minutes = 0;
            }
            seconds = 0;
            break;
        case SET_DAY:
            day++;
            if (day > days_in_month()) {
                day = 1;
            }
            break;
        case SET_MONTH:
            month++;
            if (month > 12) {
                month = 1;
            }
            fix_day();
            break;
        case SET_YEAR:
            year++;
            if (year > 2099) {
                year = 2000;
            }
            fix_day();
            break;
        case SET_ALARM_HOURS:
            alarm_hours++;
            if (alarm_hours == 24) {
                alarm_hours = 0;
            }
            alarm_on = 1;           // setting the alarm turns it on
            break;
        case SET_ALARM_MINUTES:
            alarm_minutes++;
            if (alarm_minutes == 60) {
                alarm_minutes = 0;
            }
            alarm_on = 1;
            break;
        case SET_FORMAT:
            format_12 = !format_12;
            break;
    }
}

/* ---- the screen ---- */

void show_two_digits(unsigned char value) {
    char text[4];

    if (value < 10) {
        lcd_putchar('0');
    }
    itoa(value, text);
    lcd_puts(text);
}

void show_weekday(void) {
    switch (weekday()) {
        case 0: lcd_putsf("Sun"); break;
        case 1: lcd_putsf("Mon"); break;
        case 2: lcd_putsf("Tue"); break;
        case 3: lcd_putsf("Wed"); break;
        case 4: lcd_putsf("Thu"); break;
        case 5: lcd_putsf("Fri"); break;
        case 6: lcd_putsf("Sat"); break;
    }
}

/* first row: the time, AM or PM, and ALM when the alarm is on */
void show_time_row(void) {
    unsigned char shown_hours = hours;

    if (format_12) {
        shown_hours = hours % 12;
        if (shown_hours == 0) {
            shown_hours = 12;
        }
    }
    lcd_gotoxy(0, 0);
    show_two_digits(shown_hours);
    lcd_putchar(':');
    show_two_digits(minutes);
    lcd_putchar(':');
    show_two_digits(seconds);
    lcd_putchar(' ');
    if (!format_12) {
        lcd_putsf("  ");
    } else if (hours < 12) {
        lcd_putsf("AM");
    } else {
        lcd_putsf("PM");
    }
    if (alarm_on) {
        lcd_putsf("  ALM");
    } else {
        lcd_putsf("     ");
    }
}

void show_date_row(void) {
    char text[6];

    lcd_gotoxy(0, 1);
    show_weekday();
    lcd_putchar(' ');
    show_two_digits(day);
    lcd_putchar('/');
    show_two_digits(month);
    lcd_putchar('/');
    itoa(year, text);
    lcd_puts(text);
    lcd_putsf("  ");
}

/* second row while a setting is changed: its name, and its value on the right */
void show_setting_row(void) {
    unsigned int value = 0;
    char text[6];

    lcd_gotoxy(0, 1);
    switch (setting) {
        case SET_HOURS: lcd_putsf("Hours       "); value = hours; break;
        case SET_MINUTES: lcd_putsf("Minutes     "); value = minutes; break;
        case SET_DAY: lcd_putsf("Day         "); value = day; break;
        case SET_MONTH: lcd_putsf("Month       "); value = month; break;
        case SET_YEAR: lcd_putsf("Year        "); value = year; break;
        case SET_ALARM_HOURS: lcd_putsf("Alarm hours "); value = alarm_hours; break;
        case SET_ALARM_MINUTES: lcd_putsf("Alarm mins  "); value = alarm_minutes; break;
        case SET_FORMAT: lcd_putsf("Format      "); break;
    }
    if (setting == SET_YEAR) {
        itoa(value, text);
        lcd_puts(text);
    } else if (setting == SET_FORMAT) {
        if (format_12) {
            lcd_putsf(" 12h");
        } else {
            lcd_putsf(" 24h");
        }
    } else {
        lcd_putsf("  ");
        show_two_digits(value);
    }
}

void show_alarm_row(void) {
    lcd_gotoxy(0, 1);
    lcd_putsf("** ALARM **     ");
}

void show_screen(void) {
    show_time_row();
    if (ringing && seconds % 2 == 0) {
        show_alarm_row();               // blinks every second
    } else if (setting != SET_NONE) {
        show_setting_row();
    } else {
        show_date_row();
    }
}

void main(void) {
    unsigned char ticks;

    DDRA |= 0xF7;
    DDRB |= (1 << BUZZER);
    PORTD |= 0x0C;                      // pull-ups for the two buttons

    lcd_init(16);
    lcd_gotoxy(5, 0);
    lcd_putsf("Negar");
    delay_ms(1000);
    lcd_clear();

    hours = 0;
    minutes = 0;
    seconds = 0;
    day = 1;
    month = 1;
    year = 2025;
    alarm_hours = 7;
    alarm_minutes = 0;
    alarm_on = 0;
    ringing = 0;
    format_12 = 0;
    setting = SET_NONE;
    pending_seconds = 0;
    mode_pressed = 0;
    adjust_pressed = 0;
    show_screen();

    TCCR1A = 0;
    TCCR1B = (1 << 3) | (1 << 2);       // CTC mode, the clock divided by 256 is 31250 Hz
    OCR1A = 31249;                      // 31250 counts are one second
    TIMSK |= (1 << 4);                  // interrupt when the counter reaches OCR1A
    MCUCR = 0x0A;                       // both buttons interrupt on the falling edge
    GIFR = 0xC0;
    GICR |= (1 << 7) | (1 << 6);
    SREG |= (1 << 7);

    while (1) {
        // take the seconds the timer has counted, the timer must not add one in the middle of it
        TIMSK &= ~(1 << 4);
        ticks = pending_seconds;
        pending_seconds = 0;
        TIMSK |= (1 << 4);
        if (ticks > 0) {
            while (ticks > 0) {
                count_second();
                ticks--;
            }
            show_screen();
        }

        // after a press, the delay ignores the bouncing of the button
        if (mode_pressed) {
            press_mode();
            show_screen();
            delay_ms(200);
            mode_pressed = 0;
        }
        if (adjust_pressed) {
            press_adjust();
            show_screen();
            delay_ms(200);
            adjust_pressed = 0;
        }
        delay_ms(10);
    }
}
