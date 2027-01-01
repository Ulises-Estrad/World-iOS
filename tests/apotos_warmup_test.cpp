#include "apotos_warmup.h"
#include <cassert>
#include <cstdint>

struct Entry { uint64_t hash; };
struct Shader { const Entry* shaderCacheEntry; };
struct State
{
    bool instancing = true;
    unsigned sampleCount = 1;
    bool enableAlphaToCoverage = false;
    uint32_t specConstants = 0x14;
    const Entry* vertexDeclaration = nullptr;
    const Shader* vertexShader = nullptr;
    const Shader* pixelShader = nullptr;
};

int main()
{
    constexpr uint32_t alpha = 2;
    Entry declaration{0x7F12180DC3A24B53ULL};
    Entry vertex{0xA3CD49F172D99214ULL}, pixel{0xD5EA32DB758EF0B8ULL};
    Shader vs{&vertex}, ps{&pixel};
    State original;
    original.vertexDeclaration = &declaration;
    original.vertexShader = &vs;
    original.pixelShader = &ps;

    auto check = [&](State state, int expected) {
        const auto before = state.specConstants;
        int submitted = 0;
        PrewarmApotosAlpha(state, alpha, [&](State& copy, const char*) {
            assert(&state != &copy);
            assert(copy.vertexShader == &vs && copy.pixelShader == &ps);
            assert(copy.specConstants == (before | alpha));
            // The engine sanitizes the copy before enqueuing it.
            copy.specConstants &= 16 | 10;
            assert(copy.specConstants == 0x12);
            ++submitted;
        });
        assert(submitted == expected);
        assert(state.specConstants == before);
    };
    check(original, 1);
    vertex.hash = 0xCF28F33974EC44F6ULL;
    check(original, 1);
    pixel.hash = 0xE105CB09EA634E60ULL;
    check(original, 0);
    vertex.hash = 0xFF5A2C4C81AA6FDFULL;
    check(original, 1);

    auto other = original;
    other.sampleCount = 4;
    check(other, 0);
    other = original;
    other.instancing = false;
    check(other, 0);
    other = original;
    other.enableAlphaToCoverage = true;
    check(other, 0);
    other = original;
    other.specConstants |= alpha;
    check(other, 0);
    other = original;
    other.pixelShader = nullptr;
    check(other, 0);
    other = original;
    other.vertexDeclaration = nullptr;
    check(other, 0);
    ++declaration.hash;
    check(original, 0);
    --declaration.hash;
    vs.shaderCacheEntry = nullptr;
    check(original, 0);
}
