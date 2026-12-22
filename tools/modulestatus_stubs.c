// Undo is the application UI's, and the chain builder never reaches it from a tool.
#include <stdbool.h>
#include <stdint.h>
void undo_push_param_change(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g) {
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g;
}

bool undo_applying(void) {
    return false;
}

void undo_begin_up_rates(uint32_t slot, uint32_t location) {
    (void)slot;
    (void)location;
}

void undo_commit_up_rates(void) {
}
