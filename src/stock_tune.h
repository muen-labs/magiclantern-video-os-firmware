#ifndef STOCK_TUNE_H
#define STOCK_TUNE_H

struct event;

/* Temporary touch-only shortcuts for the clean lvgl_ui test build. */
int stock_tune_redraw(void);
int stock_tune_handle_event(struct event *event);

#endif
