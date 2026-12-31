// QuasiOS (Apache 2.0): the decoder's memory, in PSRAM when the board has it (its tables are
// read often: the internal RAM if there is no PSRAM, or it runs out). Zeroed, as Helix expects.
#include <string.h>
#include <esp_heap_caps.h>
#include "utils/helix_memory.h"
void *helix_malloc(int size) {
  void *p = heap_caps_calloc(1, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = heap_caps_calloc(1, size, MALLOC_CAP_8BIT);
  return p;
}
void helix_free(void *ptr) { heap_caps_free(ptr); }
