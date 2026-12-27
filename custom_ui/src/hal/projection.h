// Which phone interface is selected in Settings: Android Auto or CarPlay.
//
// Each has its own program that talks to the phone and shows the video: androidauto-sidecar
// (micro_aap) and carplay-sidecar (micro_carplay). Only the selected one runs. Both take the same
// commands over a local socket, so AndroidAutoClient and the projection screen serve either.
#pragma once

namespace hal {

struct Projection {
    const char * name;     // for the user
    const char * program;  // its file name
    const char * socket;
    bool carplay;
};

const Projection & selected_projection();

// Saves the choice, stops the other program and starts this one. Returns at once.
void select_projection(bool carplay);

// Release images don't have the CarPlay program yet.
bool projection_installed();

// Starts the selected program, unless one runs already. Returns at once. Its output goes to ours.
// CarPlay's program ends when Bluetooth or Wi-Fi goes away, so it's started again after a while.
void start_projection_program();

// While CarPlay runs, the phone needs no Bluetooth and leaves it on purpose.
bool carplay_running();

}  // namespace hal
