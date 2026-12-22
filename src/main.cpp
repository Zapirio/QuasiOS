// QuasiOS - a tiny operating system for QuasiPC (ESP32-C6, small SPI LCD or e-ink, microSD).
//
// It runs one process at a time, used from a phone's web browser:
//   kernel.h          hardware and shared services: screen, storage, network,
//                     accounts, web server, common helpers
//   app_common.h      the shared web shell of the apps, LCD text helpers
//   proc_nas.h        the NAS: the default process (files, network drive, and the
//                     apps that live inside it: Gallery, Music, Share, Space,
//                     QuasiPets, ESP Server, Firmware Update)
//   proc_*.h          the other built-in apps; proc_script.h runs the Lua script
//                     apps installed on the microSD
//   autom.h           Q Automate: rules checked whatever process runs
//   os.h              process table, boot, main loop, system web API, console
// The whole map is in README.h. To add a built-in app: write proc_<name>.h with
// start/tick/stop, include it here and add a line to PROCS in os.h (or make a
// script app: docs/APP_DEVELOPMENT.txt).
#include "kernel.h"
#include "app_common.h"
#ifdef QUASIOS_BT
// QuasiOS-BT: only Blue Radar, with Bluetooth. Kept on the microSD and started
// through the loader (runtime.h, src/loader/). Built by the "bt" environment.
#include "runtime.h"
#include "netinfo.h"
#include "proc_blueradar.h"
#include "proc_script.h"   // script apps with the "bluetooth" permission run here (the ble module)
#else
#include "runtime.h"
#include "sdpages.h"   // the pages of Music, Gallery, Phone to SD, Vault: on the microSD
#include "logo.h"
#include "netinfo.h"
#include "shred.h"     // Files > Shred, and the originals the Vault has encrypted
#include "proc_nas.h"
#include "bt_stub.h"
#include "proc_clock.h"
#include "proc_checklist.h"
#include "proc_notes.h"
#include "proc_numerini.h"
#include "proc_extender.h"
#include "proc_transfer.h"
#include "proc_vault.h"
#include "proc_backup.h"
#include "proc_script.h"
#include "pets.h"
#endif
#include "os.h"

void setup() { osBoot(); }
void loop() { osTick(); }
