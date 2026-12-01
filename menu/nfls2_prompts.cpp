// Xbox-style button prompts: the game's GameCube prompt textures are repainted as they are
// decoded (gcn-recomp gcn_set_texture_replacer), with original art from tools/gen_prompts.py,
// each showing the Xbox button that performs that action under the port's mapping.
#include <cstdint>
#include <cstring>
#include "prompts_rgba.h"

void nfls2_prompts_paint(uint64_t hash, uint32_t level, uint32_t w, uint32_t h, uint32_t* rgba) {
    for (const PromptArt& a : kPromptArt) {
        if (a.hash != hash) continue;
        // Point-sample the art to this level's size (level 0 is the art's own size).
        for (uint32_t y = 0; y < h; y++)
            for (uint32_t x = 0; x < w; x++)
                rgba[y * w + x] = a.rgba[(y * a.h / h) * a.w + (x * a.w / w)];
        (void)level;
        return;
    }
}

extern "C" void nfls2_tex_set_prompts(int xbox_on);
extern "C" void nfls2_prompts_apply(int xbox) { nfls2_tex_set_prompts(xbox); }
