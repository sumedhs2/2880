/*
 * music.c
 *
 *  Created on: Dec 1, 2023
 *      Author:
 */

#include "music.h"
#include "stdio.h"
#include "open_interface.h"

// Define note values
#define G4  67
#define A4  69
#define B4  71
#define C5  72
#define D5  74
#define E5  76
#define REST 0

#define B6 95
#define B5 83
#define AS6 94
#define FS6 90
#define DS6 87
#define CS6 85
#define E6 88

unsigned char chorus_notes_alarm[] = {
    B6, C5, B6, C5 // "And desert you!"
};

  // Note length (adjust as needed)

unsigned char chorus_durations_alarm[] = {
    20, 20, 20, 20
};
void play_alarm(oi_t *self) {
    // Load the chorus into song index 0
    oi_loadSong(0, 5, chorus_notes_alarm, chorus_durations_alarm);  // 28 notes in total for the chorus

    // Play the song at index 0
    oi_play_song(0);

    // Wait for the song to finish playing
    do {
        oi_update(self);
    } while (self->songPlaying);
}


// Define the notes and durations for the chorus of "Never Gonna Give You Up"
unsigned char chorus_notes_nggyu[] = {
    G4, A4, C5, A4, E5, E5, D5, REST, // "Never gonna give you up"
    G4, A4, C5, A4, D5, D5, C5, B4, A4, // "Never gonna let you down"
    G4, A4, C5, A4, C5, D5, B4, A4, G4,// "Never gonna run around"
    G4, D5, C5 // "And desert you!"
};

  // Note length (adjust as needed)

unsigned char chorus_durations_nggyu[] = {
    10, 10, 10, 10, 30, 30, 20, 40,
    10, 10, 10, 10, 30, 30, 30, 10, 20,
    10, 10, 10, 10, 40, 20, 30, 10, 40, 20,
    40, 40, 80
};

void play_nggyu(oi_t *self) {
    // Load the chorus into song index 0
    oi_loadSong(0, 30, chorus_notes_nggyu, chorus_durations_nggyu);  // 28 notes in total for the chorus

    // Play the song at index 0
    oi_play_song(0);

    // Wait for the song to finish playing
    do {
        oi_update(self);
    } while (self->songPlaying);
}

unsigned char chorus_notes_aty[] = {
    B6, B5, B6, AS6, B5, AS6, FS6, DS6, CS6, B5,
    B6, B5, B6, AS6, B5, AS6, FS6, B5, FS6, B5, FS6, B5, DS6, E6, DS6, B5,
    B6, B5, B6, AS6, B5, AS6, FS6, DS6, CS6, B5,
    DS6, CS6, B5, DS6, CS6, B5, FS6, CS6
};

  // Note length (adjust as needed)

unsigned char chorus_durations_aty[] = {
    10, 10, 10, 10, 10, 10, 60, 20, 10, 10,
    10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10,
    10, 10, 10, 10, 10, 10, 60, 20, 10, 10,
    10, 10, 10, 10, 10, 10, 60, 40
};

void play_aty(oi_t *self) {
    // Load the chorus into song index 0
    oi_loadSong(0, 45, chorus_notes_aty, chorus_durations_aty);

    // Play the song at index 0
    oi_play_song(0);

    // Wait for the song to finish playing
    do {
        oi_update(self);
    } while (self->songPlaying);
}

