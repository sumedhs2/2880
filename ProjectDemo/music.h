/*
 * music.h
 *
 *  Created on: Dec 1, 2023
 *      Author:
 */

#ifndef MUSIC_H_
#define MUSIC_H_

#include "Timer.h"
#include <inc/tm4c123gh6pm.h>
#include "lcd.h"
#include "open_interface.h"

void load_song();

void play_nggyu(oi_t *self);
void play_aty(oi_t *self);
void play_alarm(oi_t *self);

void do_music();


#endif /* MUSIC_H_ */
