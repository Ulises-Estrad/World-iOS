#include <kernel/xam.h>
#include <patches/story.h>
#include <mutex>
#define PL_MPEG_IMPLEMENTATION
#include "story/pl_mpeg.h"

// Use the same controller atlas and UVs as the native option prompts.
extern std::tuple<std::tuple<ImVec2, ImVec2>, GuestTexture*> GetButtonIcon(EButtonIcon icon);

// The host owns the swap chain throughout the movie. Pump input and present
// without advancing the guest document or handing a skip press to the menu.
namespace Story {
namespace {
GuestTexture* picture = nullptr;
float ring = 0.f;
float skipFade = 0.f;
double revealStart = -1.;
std::atomic_bool playing{false};
std::mutex audioLock;
plm_audio_t* soundtrack = nullptr;
plm_samples_t* block = nullptr;
unsigned cursor = 0;
uint64_t played = 0;
float outGain = 1;
bool fadeOut = false;

// Arcade uses PlayStation prompts. Cross is the south (A) slot, even
// before SDL identifies the controller during the opening movie.
constexpr uint16_t skipPadButton = XAMINPUT_GAMEPAD_A;
std::atomic_uint16_t releaseMask{0};

#ifdef UNLEASHED_RECOMP_IOS
// UIKit owns the event pump on iOS. Send just the corner hold to the
// guest worker, without installing a permanent touch control on the film.
std::atomic<SDL_FingerID> finger{-1};
int SDLCALL touchSkip(void*, SDL_Event* event) {
    if (event->type == SDL_APP_WILLENTERBACKGROUND) finger = -1;
    if (event->type == SDL_FINGERDOWN || event->type == SDL_FINGERUP ||
        event->type == SDL_FINGERMOTION) {
        const auto& t = event->tfinger;
        if (event->type == SDL_FINGERDOWN && t.x > .86f && t.y > .73f)
            finger = t.fingerId;
        else if (finger == t.fingerId && (event->type == SDL_FINGERUP || t.x <= .86f || t.y <= .73f))
            finger = -1;
    }
    return 1;
}
#endif

bool skipButton() {
    if (!GameWindow::s_isFocused) return false;
#ifdef UNLEASHED_RECOMP_IOS
    if (finger != -1) return true;
#endif
    if (SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_X]) return true;
    XAMINPUT_STATE pad{};
    if (!hid::IsInputAllowed()) return false;
    hid::GetState(0, &pad);
    return (pad.Gamepad.wButtons & skipPadButton) != 0;
}

plm_buffer_t* openStream(const std::filesystem::path& path) {
#ifdef _WIN32
    auto* f = _wfopen(path.c_str(), L"rb");
#else
    auto* f = fopen(path.c_str(), "rb");
#endif
    return f ? plm_buffer_create_with_file(f, 1) : nullptr;
}

void upload(plm_frame_t* frame) {
    // Reuse one dynamic texture per aspect ratio across movie replays.
    static GuestTexture* textures[2]{};
    auto& texture = textures[frame->height == 432];
    if (!texture)
        texture = CreateTexture(frame->width, frame->height, 1, 1, 0, D3DFMT_A8B8G8R8, 0, 0);
    picture = texture;
    GuestLockedRect rect{};
    const bool first = !texture->mappedMemory;
    LockTextureRect(texture, 0, &rect);
    if (first) memset(texture->mappedMemory, 0xff, rect.pitch * frame->height);
    plm_frame_to_rgba(frame, static_cast<uint8_t*>(texture->mappedMemory), rect.pitch);
    UnlockTextureRect(texture);
}
}

bool mix(float* samples, unsigned frames, unsigned channels) {
    if (!playing.load(std::memory_order_acquire)) {
        if (requested.load() == Movie::None) return false;
        std::fill_n(samples, frames * channels, 0.f);
        return true;
    }
    std::lock_guard lock(audioLock);
    if (!soundtrack) return false;
    std::fill_n(samples, frames * channels, 0.f);
    for (unsigned i = 0; i < frames; ++i) {
        if (!block || cursor == block->count) {
            block = plm_audio_decode(soundtrack);
            cursor = 0;
            if (!block) break;
        }
        if (fadeOut) outGain = std::max(0.f, outGain - 1.f/2880.f);
        samples[i*channels] = block->interleaved[cursor*2] * outGain;
        samples[i*channels+1] = block->interleaved[cursor*2+1] * outGain;
        ++cursor;
    }
    played += frames;
    return true;
}

// Clear the stage underneath the native PDA and arrow animation once per
// frame. After the last loading draw, hold black until the decoder is ready.
static thread_local bool loadingWipe = false;
void beginLoadingWipe() {
    if (loadingWipe) return;
    loadingWipe = true;
    be<float> black[4] = {0.f, 0.f, 0.f, 1.f};
    Clear(nullptr, D3DCLEAR_TARGET, 0, black, 1.);
}

bool drawMovie() {
    // Between the old scene and the first decoded frame present the
    // cleared movie target. Never redraw the outgoing scene or its HUD.
    if (!picture) {
        const bool nativeWipe = loadingWipe;
        loadingWipe = false;
        if (requested.load() != Movie::None) return !nativeWipe;
        if (revealStart >= 0.) {
            // All four supplied movies end on black. Start the reveal at
            // the first actual frame after the movie, even on slow loads.
            if (revealStart == 0.) revealStart = ImGui::GetTime();
            float t = float((ImGui::GetTime() - revealStart) / .25);
            if (t >= 1.f) revealStart = -1.;
            else ImGui::GetForegroundDrawList()->AddRectFilled(
                {0,0}, ImGui::GetIO().DisplaySize,
                IM_COL32(0,0,0,int(255.f*(1.f-t*t*(3.f-2.f)))));
        }
        return false;
    }
    auto* draw = ImGui::GetBackgroundDrawList();
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    const float scale = std::min(size.x / picture->width, size.y / picture->height);
    const float x = (size.x - picture->width * scale) * .5f;
    const float y = (size.y - picture->height * scale) * .5f;
    draw->AddImage(picture, {x,y}, {size.x-x,size.y-y});
    if (ring > 0) {
        const float unit = std::max(14.f, size.y * .032f);
        const ImVec2 c{size.x-2.65f*unit, size.y-2.22f*unit};
        const auto [uv, atlas] = GetButtonIcon(EButtonIcon::A);
        const float d = unit*.79f;
        // controller.dds pads the 40px cross cell. Align the ring with
        // the visible rim and leave a one-pixel gap at 720p.
        const float width = std::max(2.f, unit*.115f);
        const float r = d*.855f + width*.5f;
        const float offset = d*.045f;
        const auto previous = draw->Flags;
        draw->Flags |= ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedFill;
        draw->Flags &= ~ImDrawListFlags_AntiAliasedLinesUseTex;
        draw->AddCircleFilled(c, r+width, IM_COL32(4,8,18,136), 96);
        if (atlas)
            draw->AddImage(atlas, {c.x+offset-d,c.y+offset-d}, {c.x+offset+d,c.y+offset+d},
                           std::get<0>(uv), std::get<1>(uv));
        draw->PathArcTo(c, r, 0.f, 6.283185307f, 128);
        draw->PathStroke(IM_COL32(255,255,255,80), 0, width);
        const float angle = -1.570796327f + 6.283185307f*ring;
        draw->PathArcTo(c, r, -1.570796327f, angle, std::max(2, int(std::ceil(128*ring))));
        draw->PathStroke(IM_COL32_WHITE, 0, width);
        draw->AddCircleFilled({c.x,c.y-r}, width*.5f, IM_COL32_WHITE, 16);
        draw->AddCircleFilled({c.x+r*std::cos(angle),c.y+r*std::sin(angle)}, width*.5f, IM_COL32_WHITE, 16);
        draw->Flags = previous;
    }
    if (skipFade > 0.f)
        draw->AddRectFilled({0,0}, size, IM_COL32(0,0,0,int(255.f*skipFade)));
    return true;
}

static void play(Movie movie) {
    static constexpr const char* files[] = {"", "Fleet", "Awakening", "Colossus", "Perfect"};
    const std::string name = files[unsigned(movie)];
    const auto dir = GetGamePath() / "Story";
    auto* videoFile = openStream(dir / (name + ".m1v"));
    if (!videoFile) return;
    std::unique_ptr<plm_video_t, decltype(&plm_video_destroy)> video(
        plm_video_create_with_buffer(videoFile, 1), plm_video_destroy);
    bool japanese = Config::VoiceLanguage == EVoiceLanguage::Japanese;
    auto* audioFile = openStream(dir / (name + (japanese ? ".ja.mp2" : ".en.mp2")));
    if (!audioFile) return;
    std::unique_ptr<plm_audio_t, decltype(&plm_audio_destroy)> audio(
        plm_audio_create_with_buffer(audioFile, 1), plm_audio_destroy);
    plm_video_set_no_delay(video.get(), 1);
    const auto height = plm_video_get_height(video.get());
    if (plm_video_get_width(video.get()) != 1024 || (height != 432 && height != 576) ||
        plm_audio_get_samplerate(audio.get()) != 48000) return;
    auto* frame = plm_video_decode(video.get());
    if (!frame) return;
    LOGFN("Story movie {} ({})", name, japanese ? "ja" : "en");
    using Clock = std::chrono::steady_clock;
    SkipHold hold;
    auto last = Clock::now();
    double elapsed = 0, skipAt = -1;
    ring = skipFade = 0;
    upload(frame);
    {
        std::lock_guard lock(audioLock);
        soundtrack = audio.get();
        block = nullptr;
        played = 0;
        fadeOut = false;
        outGain = 1;
        playing = true;
    }
#ifdef UNLEASHED_RECOMP_IOS
    finger = -1;
    SDL_AddEventWatch(touchSkip, nullptr);
#endif
    while (frame) {
#ifndef UNLEASHED_RECOMP_IOS
        if (std::this_thread::get_id() == g_mainThreadId) {
            SDL_PumpEvents();
            SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
            GameWindow::Update();
        }
#endif
        const auto now = Clock::now();
        double dt = std::chrono::duration<double>(now-last).count();
        last = now;
        elapsed += std::min(dt, .2);
        double position;
        {
            std::lock_guard lock(audioLock);
            position = played/48000.;
        }
        // Keep silent or unavailable output devices from stalling the story.
        if (std::abs(position-elapsed) > .35) position = elapsed;
        if (skipAt < 0 && hold.update(skipButton(), dt)) {
            skipAt = elapsed;
            std::lock_guard lock(audioLock);
            fadeOut = true;
        }
        ring = hold.holding ? float(std::clamp(hold.seconds, .001, 1.)) : 0.f;
        if (skipAt >= 0) {
            skipFade = float(std::min(1., (elapsed - skipAt) / .15));
            if (skipFade >= 1.f) {
                Video::Present();
                Video::WaitOnSwapChain();
                break;
            }
        }
        bool changed = false;
        while (position >= frame->time + 1.0 / plm_video_get_framerate(video.get())) {
            frame = plm_video_decode(video.get());
            if (!frame) break;
            changed = true;
        }
        if (!frame) break;
        if (changed) upload(frame);
        Video::Present();
        Video::WaitOnSwapChain();
    }
    {
        std::lock_guard lock(audioLock);
        playing = false;
        soundtrack = nullptr;
        block = nullptr;
    }
#ifdef UNLEASHED_RECOMP_IOS
    SDL_DelEventWatch(touchSkip, nullptr);
#endif
    if (skipAt >= 0 || hold.holding)
        releaseMask = skipPadButton;
    picture = nullptr;
    // Awakening already waits for the native rank packet under black.
    revealStart = movie == Movie::Awakening ? -1. : 0.;
    LOGFN("Story movie {} finished at {:.2f}, skip={}",name,elapsed,skipAt>=0);
}

Movie playPending() {
    if (requested == Movie::None || std::this_thread::get_id() != g_presentThreadId)
        return Movie::None;
    // Finish the native loading animation before starting the movie clock.
    const Movie next = requested.load();
    if (App::s_isLoading && (next == Movie::Perfect || next == Movie::Colossus))
        return Movie::None;
    const Movie movie = requested.exchange(Movie::None);
    if (movie != Movie::None) {
#ifdef UNLEASHED_RECOMP_IOS
        static constexpr const char* names[] = {"none","Fleet","Awakening","Colossus","Perfect"};
        IOSPerformance::SetMovie(names[unsigned(movie)]);
#endif
        play(movie);
#ifdef UNLEASHED_RECOMP_IOS
        IOSPerformance::SetMovie("none");
#endif
    }
    // A missing or unsupported stream must release the same continuation.
    return movie;
}
}

void QueueStoryIntro() { Story::title(); }

uint16_t FilterStorySkip(uint16_t buttons) {
    // Hold-to-skip must not also confirm a prompt on the following frame.
    if (Story::releaseMask.load(std::memory_order_relaxed))
        buttons &= ~Story::releaseMask.fetch_and(buttons);
    return buttons;
}
