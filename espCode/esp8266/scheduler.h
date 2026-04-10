#include "app_state.h"
#pragma once

void runDhtTask(AppState& state, unsigned long now);
void runMicTask(AppState& state, unsigned long now);
void runBuzzerCheck(AppState& state, unsigned long now);

void runSystemLEDTask(AppState& state, unsigned long now);