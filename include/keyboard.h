
#pragma once
#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <stdbool.h>

// --------------------------------------------------
// Keyboard modifiers
// --------------------------------------------------

typedef struct {
    bool left_shift;
    bool right_shift;

    bool left_ctrl;
    bool right_ctrl;

    bool left_alt;
    bool right_alt;

    bool caps_lock;
} keyboard_modifiers_t;


// --------------------------------------------------
// Keyboard event types
// --------------------------------------------------

typedef enum {
    KEY_NONE,

    // Ordinary character
    KEY_CHAR,

    // Navigation
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,

    // Editing
    KEY_DELETE,
    KEY_INSERT,
    KEY_HOME,
    KEY_END,

    // Scrolling
    KEY_PAGE_UP,
    KEY_PAGE_DOWN

} key_type_t;


// --------------------------------------------------
// Keyboard event
// --------------------------------------------------

typedef struct {
    key_type_t type;
    char character;
} keyboard_event_t;


// --------------------------------------------------
// Global modifier state
// --------------------------------------------------

extern volatile keyboard_modifiers_t keyboard_modifiers;


// --------------------------------------------------
// Initialization
// --------------------------------------------------

void keyboard_init(void);


// --------------------------------------------------
// Interrupt handler
// --------------------------------------------------

void keyboard_irq_handler(void);


// --------------------------------------------------
// Event input
// --------------------------------------------------

// Non-blocking event input
keyboard_event_t keyboard_poll_event(void);

// Blocking event input
keyboard_event_t keyboard_waitforevent(void);


// --------------------------------------------------
// Character input (backwards compatibility)
// --------------------------------------------------

// Non-blocking character input
char keyboard_poll(void);

// Blocking character input
char keyboard_waitforkeypress(void);


// --------------------------------------------------
// Modifier access
// --------------------------------------------------

const volatile keyboard_modifiers_t*
keyboard_get_modifiers(void);

#endif
