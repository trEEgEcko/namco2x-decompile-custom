/* s21_cabinet.h -- Solvalou's cabinet: the light bar, the overhead panel, the screen's look, the pointer (s21_cabinet.c) */
#ifndef S21_CABINET_H
#define S21_CABINET_H
#include <stdbool.h>
#include "eng_ui.h"
void s21_cabinet_init(void);                          /* after the settings file is loaded */
const eng_ui_page *s21_cabinet_page(void);            /* the menu's Cabinet page */
bool s21_cabinet_hide_pointer(void);
bool s21_cabinet_overhead(void);
int  s21_cabinet_strips(int h);                       /* the tallest the main picture may be in a picture h tall: room above / below for the panel and the light bar */                      /* show the overhead panel (the board's top 93 lines) above the picture */
void s21_cabinet_overlay(int x, int y, int w, int h); /* every frame, over the picture (ss22_host_game.overlay) */
#endif
