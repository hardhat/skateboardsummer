#include <stdint.h>
#include <zvb_gfx.h>

void __assets__(void);

extern uint8_t _palette_end;
extern uint8_t _palette_start;

gfx_error load_palette(gfx_context* ctx);
