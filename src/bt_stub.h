// Blue Radar is not inside QuasiOS: with the Bluetooth stack it is a firmware
// of its own, QuasiOS-BT, kept on the microSD (runtime.h). Its line in the app
// table stays, so it shows among the apps; opening it hands over to the loader.
#pragma once
namespace br {
static void start() {}
static void tick() {}
static void stop() {}
static void redraw() {}
}
