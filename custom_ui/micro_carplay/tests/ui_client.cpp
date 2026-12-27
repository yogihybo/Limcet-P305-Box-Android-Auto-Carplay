// Runs custom_ui's own code for choosing and using the phone's program, without the rest of custom_ui.
// box.py gives it commands, one per line.
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "hal/androidauto_client.h"
#include "hal/bluetooth.h"
#include "hal/projection.h"

namespace hal {
void request_aa_navigate() { std::printf("navigate\n"); }
}  // namespace hal

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::vector<std::unique_ptr<hal::AndroidAutoClient>> clients;
    for (int i = 0; i < 10; ++i) clients.push_back(std::make_unique<hal::AndroidAutoClient>());
    std::string line;
    hal::start_projection_program();
    while (std::getline(std::cin, line)) {
        int a = 0, b = 0;
        if (line == "status") {
            std::printf("status %s %s\n", hal::selected_projection().name, hal::cached_android_auto_status().status_line.c_str());
        } else if (std::sscanf(line.c_str(), "select %d", &a) == 1) {
            hal::select_projection(a);
        } else if (std::sscanf(line.c_str(), "touch %d %d", &a, &b) == 2) {
            // each from another client: all of them must stay connected
            for (auto & c : clients) c->sendTouch(a, b, hal::TouchAction::Move);
            std::printf("touched\n");
        } else if (std::sscanf(line.c_str(), "visible %d", &a) == 1) {
            clients[0]->setVisible(a);
            std::printf("visible %d\n", clients[1]->videoFocusNative());
        } else if (line == "running") {
            std::printf("running %d\n", hal::carplay_running());
        }
    }
}
