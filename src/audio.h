#ifndef ISKRA_AUDIO_H
#define ISKRA_AUDIO_H

#include "value.h"

/* Installs the global `music` map: play/stop/pause/resume/playing/volume. */
void isk_install_audio(VM* vm);

#endif
