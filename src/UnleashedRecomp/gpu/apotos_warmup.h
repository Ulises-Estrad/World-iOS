#pragma once
#include <cstdint>

// These instanced materials in Act 5 and Act 1 Hard also draw with alpha
// testing enabled. The embedded cache only contains the opaque templates.
template<class State, class Submit>
inline void PrewarmApotosAlpha(const State& state, uint32_t alphaTest, Submit&& submit)
{
    if (!state.instancing || state.sampleCount != 1 || state.enableAlphaToCoverage ||
        (state.specConstants & alphaTest) || !state.vertexDeclaration ||
        state.vertexDeclaration->hash != 0x7F12180DC3A24B53ULL ||
        !state.vertexShader || !state.vertexShader->shaderCacheEntry ||
        !state.pixelShader || !state.pixelShader->shaderCacheEntry)
        return;

    const auto vertex = state.vertexShader->shaderCacheEntry->hash;
    const auto pixel = state.pixelShader->shaderCacheEntry->hash;
    const bool match =
        (pixel == 0xD5EA32DB758EF0B8ULL &&
            (vertex == 0xA3CD49F172D99214ULL || vertex == 0xCF28F33974EC44F6ULL)) ||
        (pixel == 0xE105CB09EA634E60ULL && vertex == 0xFF5A2C4C81AA6FDFULL);
    if (match)
    {
        auto cutout = state;
        cutout.specConstants |= alphaTest;
        submit(cutout, "Precompiled Apotos Alpha");
    }
}
