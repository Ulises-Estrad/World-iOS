#pragma once
#include "phoenix_battle.h"
#include "titan_mix.h"
#include "titan_voice.h"
#include <atomic>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

namespace Phoenix
{
using Key = std::string;
template <class T> using Library = std::map<Key, T, std::less<>>;
struct SkinVertex
{
    Vec position, normal;
    float u, v, lightU, lightV;
    uint8_t joints[4], weights[4];
};
struct SkinMatrix
{
    float row[3][4];
    Vec transform(Vec p) const
    {
        auto r = [&](int i) {
            auto a = row[i];
            return a[0] * p.x + a[1] * p.y + a[2] * p.z + a[3];
        };
        return {r(0), r(1), r(2)};
    }
};
static_assert(sizeof(SkinVertex) == 48 && sizeof(SkinMatrix) == 48);
struct Image
{
    uint32_t w, h;
    std::vector<uint32_t> pixels;
};
// The English boss sheet is already resident for the Chun-Nan card. A
// vertical crop would cut through the italic edges. Follow their half-pixel
// slope down the 40 rows and copy the original RGBA, including the bevel,
// dark outline and translucent edge pixels. No font files or resampling.
struct NightNames
{
    struct Glyph { int x, y, width; };
    static constexpr int Width = 512, Height = 128, Rows = 40;
    static constexpr Glyph T{253,400,42}, I{275,240,19}, A{90,160,41}, N{252,160,46};
    static constexpr Glyph B{8,40,42}, G{90,0,42}, M{6,320,47}, O{211,160,41};
    static constexpr Glyph H{50,280,41}, E{211,40,43}, R{50,160,40};
    static constexpr std::array titan{T,I,T,A,N};
    static constexpr std::array big{B,I,G};
    static constexpr std::array mother{M,O,T,H,E,R};
    static constexpr int row(unsigned line) { return 1 + int(line)*43; }
    static constexpr int width(unsigned line)
    {
        int w = 22;
        if (line == 0) for (auto g : titan) w += g.width;
        if (line == 1) for (auto g : big) w += g.width;
        if (line == 2) for (auto g : mother) w += g.width;
        return w;
    }
    static Image compose(const Image &sheet)
    {
        if (sheet.w != 512 || sheet.h != 512)
            throw std::runtime_error("Expected the 512 pixel English boss sheet");
        Image result{Width,Height,std::vector<uint32_t>(Width*Height)};
        auto write = [&](int line, const auto &letters) {
            int pen = 11;
            for (auto g : letters)
            {
                for (int y=0; y<Rows; ++y)
                {
                    int shear = 10-y/2;
                    // Below the T crossbar, the first two columns catch
                    // the edge of the preceding glyph on the source sheet.
                    const int left = (g.x == T.x && g.y == T.y && y >= 13) ? 2 : 0;
                    for (int x=left; x<g.width; ++x)
                    {
                        int sx = g.x + shear + x;
                        if (sx < 0) continue;
                        result.pixels[(row(line)+y)*Width + pen+shear+x] =
                            sheet.pixels[(g.y+y)*sheet.w + sx];
                    }
                }
                pen += g.width;
            }
        };
        write(0,titan);
        write(1,big);
        write(2,mother);
        return result;
    }
};
struct Part
{
    Key texture, normal, emission, lightmap;
    uint32_t slot;
    std::vector<SkinVertex> vertices;
    std::vector<uint16_t> indices;
};
// Indexed, pre-sampled casts of ui_boss_name/name_ev, motion 01_Anim.
struct CardVertex
{
    float x, y, u, v;
    uint32_t rgba;
};
struct CardQuad
{
    uint32_t sheet;
    CardVertex corner[4];
};
static_assert(sizeof(CardQuad) == 84);
// Position and influences only. Sonic renders through the guest strips.
struct SupportPoint
{
    Vec position;
    uint8_t joints[4], weights[4];
};
static_assert(sizeof(SupportPoint) == 20);
// Cache the actual walking surface before the terrain upload releases its
// CPU mesh. A night court fits inside the existing grid at one metre per cell.
struct NightFloor
{
    ArenaCollision collision, objects;
    float center = 0;
    static Vec cellSpace(Vec p) { return {p.x * 12.f, p.y, p.z * 12.f}; }
    float height(Vec p) const
    {
        const Vec point = cellSpace(flat(p));
        const float t = collision.contact(point + Y, point - Y);
        return t <= 1.f ? 1.f - 2.f*t : center;
    }
    explicit NightFloor(const std::vector<Part> &terrain)
    {
        for (auto &part : terrain)
        {
            for (size_t i = 0; i < part.indices.size(); i += 3)
            {
                auto at = [&](int n) { return part.vertices[part.indices[i+n]].position; };
                Vec a = at(0), b = at(1), c = at(2);
                // Keep a world-space copy out to the flight boundary for landing
                // and water tests. Exclude the sea plane and submerged faces.
                constexpr float edge = Fight::NightRim + 8;
                if (std::max({a.y,b.y,c.y}) > Fight::Sea + .08f && std::min({a.y,b.y,c.y}) < 42.f &&
                    std::min({a.x,b.x,c.x}) <= edge && std::max({a.x,b.x,c.x}) >= -edge &&
                    std::min({a.z,b.z,c.z}) <= edge && std::max({a.z,b.z,c.z}) >= -edge)
                    objects.add(a,b,c);
                // Keep the paving, mortar and top of the floe. Reject the
                // sea, underside, cliff walls and distant scenery.
                if (std::min({a.y,b.y,c.y}) < -1.f || std::max({a.y,b.y,c.y}) > .1f ||
                    std::abs(unit(cross(b-a,c-a)).y) < .85f) continue;
                if (std::min({a.x,b.x,c.x}) > 23 || std::max({a.x,b.x,c.x}) < -23 ||
                    std::min({a.z,b.z,c.z}) > 23 || std::max({a.z,b.z,c.z}) < -23) continue;
                collision.add(cellSpace(a),cellSpace(b),cellSpace(c));
            }
        }
        center = height({});
    }
};

struct Data
{
    std::array<std::vector<CardQuad>, Fight::NameTime> nameCard;
    Library<Image> textures;
    Library<std::vector<Part>> meshes;
    ArenaCollision arena;
    std::vector<SupportPoint> support;
    struct Tower
    {
        Key whole;
        struct Piece
        {
            Key key;
            Vec pivot;
        };
        std::array<Piece, 15> pieces;
    };
    std::array<Tower, ArenaCollision::TowerCount> towers;
    std::vector<Vec> torches;
    std::streampos rigOffset;
    TitanMix::Bank audio;
    struct File : std::ifstream
    {
        explicit File(const std::filesystem::path &path) : std::ifstream(path, std::ios::binary)
        {
            exceptions(std::ios::badbit | std::ios::failbit);
        }
        unsigned number(unsigned limit)
        {
            uint32_t i;
            read(reinterpret_cast<char *>(&i), 4);
            if (i > limit)
                throw std::runtime_error("Invalid Phoenix asset count");
            return i;
        }
        Key name()
        {
            Key key(number(160), 0);
            read(key.data(), key.size());
            return key;
        }
        template <class T> void readArray(std::vector<T> &dst, size_t n)
        {
            if (!n || n * sizeof(T) > 64000000)
                throw std::runtime_error("Invalid Phoenix asset size");
            dst.resize(n);
            read(reinterpret_cast<char *>(dst.data()), sizeof(T) * n);
        }
    };
    explicit Data(const std::filesystem::path &source)
    {
        File f(source);
        if (f.number(~0u) != 0x38584850u)
            throw std::runtime_error("Expected PHX8");
        f.seekg(f.number(11347), std::ios::cur); // SceneEffect is loaded with the resident archive.
        readGeometry(f);
        readStage(f);
    }
    void readGeometry(File &f, unsigned route = 0)
    {
        // Both trial files use the original two arena prefixes internally.
        // Namespace the city pair before inserting anything into the live bank.
        // Skip the other arena entirely, especially on memory-limited devices.
        auto include = [&](const Key &name) {
            if (!route) return true;
            return !name.starts_with((route == 1 || route == 4) ? "ho/" : "ap/");
        };
        auto qualify = [&](Key key) {
            if (route >= 4) {
                if (key.starts_with("ap/")) key.replace(0, 3, "ny/");
                else if (key.starts_with("ho/")) key.replace(0, 3, "dg/");
                else if (key == "mat_trial_names") key = "mat_city_names";
            }
            return key;
        };
        for (unsigned i = f.number(760); i--;)
        {
            auto raw = f.name();
            auto name = qualify(raw);
            unsigned w=f.number(4096), h=f.number(4096);
            if (!include(raw) || textures.contains(name)) {
                f.seekg(std::streamoff(w)*h*4, std::ios::cur);
                continue;
            }
            auto &tex = textures[name];
            tex.w = w; tex.h = h;
            f.readArray(tex.pixels, tex.w * tex.h);
        }
        for (unsigned i = f.number(1024); i--;)
        {
            auto raw = f.name();
            if (!include(raw)) {
                for (int j=0; j<4; j++) f.name();
                f.number(2);
                unsigned vertices=f.number(65535), indices=f.number(2000000);
                f.seekg(std::streamoff(vertices)*sizeof(SkinVertex)+indices*2, std::ios::cur);
                continue;
            }
            auto &p = meshes[qualify(raw)].emplace_back();
            p.texture = qualify(f.name());
            p.normal = qualify(f.name());
            p.emission = qualify(f.name());
            p.lightmap = qualify(f.name());
            p.slot = f.number(2);
            for (auto key : {&p.texture, &p.normal, &p.emission, &p.lightmap})
                if (!key->empty() && !textures.contains(*key))
                    throw std::runtime_error("Unbound Phoenix texture");
            unsigned v = f.number(65535), n = f.number(2000000);
            f.readArray(p.vertices, v);
            f.readArray(p.indices, n);
            if (n % 3 || *std::max_element(p.indices.begin(), p.indices.end()) >= v)
                throw std::runtime_error("Invalid triangle range");
        }
    }
    void readStage(File &f)
    {
        for (unsigned i = f.number(128); i--;)
        {
            auto key = f.name();
            auto n = f.number(30500000);
            if (n % 2)
                throw std::runtime_error("Expected stereo clip");
            f.readArray(audio[key], n);
        }
        SuperImpact::prepare(audio);
        f.readArray(torches, f.number(128));
        f.readArray(support, f.number(65535));
        for (auto &p : support)
            for (auto joint : p.joints)
                if (joint >= 111)
                    throw std::runtime_error("Invalid player contact joint");
        if (f.number(Fight::NameTime) != Fight::NameTime || !textures.contains("mat_boss_en_001") ||
            !textures.contains("mat_result_comon_001"))
            throw std::runtime_error("Missing Phoenix name scene");
        textures.emplace("mat_trial_names", NightNames::compose(textures.at("mat_boss_en_001")));
        for (auto &frame : nameCard)
        {
            if (auto count = f.number(102))
                f.readArray(frame, count);
            for (const auto &quad : frame)
                if (quad.sheet > 1)
                    throw std::runtime_error("Invalid Phoenix name layer");
        }
        auto indexSolid = [&](const Key &key) {
            for (auto &part : meshes.at(key))
                if (part.slot == 0)
                    for (size_t k = 0; k < part.indices.size(); k += 3)
                        arena.add(part.vertices[part.indices[k]].position,
                                  part.vertices[part.indices[k + 1]].position,
                                  part.vertices[part.indices[k + 2]].position);
        };
        indexSolid("arena");
        arena.beginTowers();
        auto center = [&](const Key &key) {
            Vec lo{1.e6f, 1.e6f, 1.e6f}, hi = -lo;
            for (auto &part : meshes.at(key))
                for (auto &vertex : part.vertices)
                {
                    auto p = vertex.position;
                    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
                    hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
                }
            return (lo + hi) * .5f;
        };
        for (size_t i = 0; i < towers.size(); ++i)
        {
            auto &tower = towers[i];
            tower.whole = "tower" + std::to_string(i);
            indexSolid(tower.whole);
            arena.towers[i] = center(tower.whole);
            for (size_t j = 0; j < tower.pieces.size(); ++j)
            {
                Key key = tower.whole + "/" + std::to_string(j);
                tower.pieces[j] = {key, center(key)};
            }
        }
        if (support.empty() || !audio.contains("bird/towerbreak"))
            throw std::runtime_error("Missing Phoenix impact assets");
        if (!meshes.contains("feather") || !meshes.contains("flat_feather"))
            throw std::runtime_error("Missing Phoenix projectile model");
        rigOffset = f.tellg();
        if (f.number(256) != 218 || audio.at("night/loop").empty() || audio.at("night/intro").empty())
            throw std::runtime_error("Missing Phoenix motion or music");
    }
};

// Optional NGT1 footer after both rigs. Keep just the selected song in
// memory. Older packs end at the last rig and retain the Phoenix score.
using TrialSong = std::shared_ptr<const std::vector<short>>;
inline TrialSong readTrialSong(Data::File &f, unsigned trial)
{
    if (!trial || trial > 2 || f.peek() == std::char_traits<char>::eof())
        return {};
    if (f.number(~0u) != 0x3153554du) // MUS1
        throw std::runtime_error("Invalid night music");
    for (unsigned i = 1; i < trial; ++i)
        f.seekg(std::streamoff(f.number(20000000)) * 4, std::ios::cur);
    auto song = std::make_shared<std::vector<short>>();
    f.readArray(*song, size_t(f.number(20000000)) * 2);
    return song;
}

// The Phoenix intro plays once. Trial remixes loop from their first downbeat.
class Audio
{
    const TitanMix::Bank &bank;
    TitanMix::Bus bus;
    const std::vector<short> &intro, &loop;
    std::mutex songLock;
    TrialSong song;
    size_t cursor = 0, beginAt = 0, repeatAt = 0, fadeIn = 0;
    std::atomic<bool> rewind{false};
    // Only the mixer thread advances these, including across the switch
    // from the Phoenix track to the game's Results bus.
    float gainAtTail = 1.f;
    unsigned resultFrames = 0;
    // Keep the Phoenix's own high call and reinforce its onset with the
    // attack shriek and a lower register of the same cry. Prepare once at
    // stage load. All three layers stop before the cut to the chase camera.
    static std::vector<short> openingCall(const TitanMix::Bank &bank)
    {
        const auto &call = bank.at("bird/start"), &attack = bank.at("bird/attack");
        std::vector<short> pcm(call.size());
        const int frames = int(pcm.size() / 2);
        constexpr int onset = Fight::RoarLead * (48000 / 60);
        for (int i = 0; i < frames; ++i)
        {
            const float t = i / 48000.f;
            const float fade = 1 - ease((t - 1.58f) / .84f);
            for (int channel = 0; channel < 2; ++channel)
            {
                auto sample = [&](const auto &clip, float offset) {
                    if (offset < 0 || offset + 1 >= clip.size() / 2)
                        return 0.f;
                    const int pos = int(offset) * 2 + channel;
                    return clip[pos] + (clip[pos + 2] - clip[pos]) * (offset - int(offset));
                };
                const float throat = sample(call, (i - 720) * .662f);
                const float strike = sample(attack, (i - onset) * .802f);
                const float cry = sample(call, i * .94f);
                float s = (1.14f * cry + 1.01f * throat + .79f * strike) / 32768.f;
                // Soft knee ahead of the shared stereo bus limiter.
                pcm[2 * i + channel] = short(32760 * fade * s / std::sqrt(1 + s * s));
            }
        }
        return pcm;
    }
    const std::vector<short> roar;

  public:
    std::atomic<bool> suspended{false};
    std::atomic<float> musicGain{.64f}, effectsGain{.92f};
    std::atomic<float> whiteout{0.f};
    explicit Audio(const Data &data)
        : bank(data.audio), intro(bank.at("night/intro")), loop(bank.at("night/loop")),
          roar(openingCall(bank))
    {
    }
    void setSong(TrialSong next, unsigned route = 0)
    {
        // Stage load owns both allocation and retirement. Never release
        // a full loop on the real-time mixer thread.
        std::lock_guard guard(songLock);
        song.swap(next);
        beginAt = repeatAt = 0;
        if (route == 4 && song && song->size() >= 8160085u*2)
            repeatAt = song->size() - 8160085u*2;
        if (route == 8 && song && song->size() == (306263u+5301239u)*2) {
            // Arid Sands Night. Open on the accented phrase in bar 17.
            // On every subsequent wrap use the original cue's full loop.
            repeatAt = 306263u*2;
            beginAt = repeatAt + 1630080u*2;
        }
        reset();
    }
    void reset()
    {
        bus.clear();
        whiteout = 0.f;
        rewind = true;
    }
    void flightBoost(bool active, const TitanMix::Bank &shared)
    {
        bus.flightBoost(active, shared);
    }
    void play(Sound s, bool japanese)
    {
        if (s.name == "bird/roar")
        {
            bus.trigger(roar, s.level, 0.f, true);
            return;
        }
        // Previous PHX8 packs have only the first localized take.
        if (s.name == "triangle_growl" && !bank.contains(s.name))
            s.name = "triangle";
        auto cue = TitanMix::selectCue(bank, s.name, japanese);
        if (cue.samples)
            bus.trigger(*cue.samples, s.level, 0.f, cue.voice);
    }
    void mix(float *out, size_t frames, unsigned channels, bool menu = false)
    {
        // The host supplies the menu beeps. Continue the song from its live
        // sample position, but leave combat voices and effects frozen.
        if (!menu)
            std::fill_n(out, frames * channels, 0.f);
        if (suspended || channels < 2)
            return;
        std::unique_lock guard(songLock, std::try_to_lock);
        if (!guard) return;
        const auto &track = song;
        const size_t lead = track ? 0 : intro.size();
        const auto &repeat = track ? *track : loop;
        if (rewind.exchange(false) || cursor >= lead + repeat.size())
        {
            cursor = beginAt;
            fadeIn = beginAt ? 480 : 0;
            gainAtTail = 1.f;
            resultFrames = 0;
        }
        const float gain = musicGain.load() / 32768.f;
        for (size_t i = 0; i < frames; i++)
        {
            const bool first = cursor < lead;
            const auto &pcm = first ? intro : repeat;
            size_t n = first ? cursor : cursor - lead;
            const float volume = fadeIn ? gain * (1.f - float(fadeIn--)/480.f) : gain;
            out[i * channels] += pcm[n] * volume;
            out[i * channels + 1] += pcm[n + 1] * volume;
            cursor += 2;
            if (cursor == lead + repeat.size())
                cursor = track ? repeatAt : lead;
        }
        guard.unlock();
        bus.mix(out, frames, channels, effectsGain.load(), !menu);
        // Fade after the limiter so its release cannot lift the music back
        // up under the white screen. Interpolate at sample rate, including
        // the last block before silence. The slam and its tail play first.
        const float target = 1.f - whiteout.load();
        if (frames && (target != 1.f || gainAtTail != 1.f))
        {
            const float step = (target - gainAtTail) / float(frames);
            for (size_t i = 0; i < frames; ++i)
            {
                const float weight = gainAtTail + step * float(i + 1);
                out[i * channels] *= weight;
                out[i * channels + 1] *= weight;
            }
            gainAtTail = target;
        }
    }
    void fadeInResults(float *out, size_t frames, unsigned channels)
    {
        // The game supplies the new mix. Bring all its channels in together
        // over 150 ms, starting at zero even if the last video tick was late.
        constexpr unsigned duration = 48000 * 150 / 1000;
        for (size_t i = 0; i < frames && resultFrames < duration; ++i, ++resultFrames)
        {
            const float weight = ease(float(resultFrames) / duration);
            for (unsigned c = 0; c < channels; ++c)
                out[i * channels + c] *= weight;
        }
    }
};
} // namespace Phoenix
