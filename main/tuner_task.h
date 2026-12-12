#pragma once

// Owns the audio input and the motor. Takes commands from ui_task, publishes status.
void tuner_task(void *arg);
