// The interactive app's editable state, shared by the window and its panel.
#pragma once

#include "core/Params.h"

struct AppState {
    Scene scene;                 // current pattern and look (hasLook = true)
    ViewState view;
    bool paused = false;
    bool reseedOnChange = true;  // re-seed when a preset is picked
    bool hideCursor = false;
    float brush = 0.02f;         // fraction of grid height
    int gridDiv = 2;             // index into kGridDivs: 1/3 of the screen by default
    int monitorW = 1920, monitorH = 1080;
};
