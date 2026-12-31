#pragma once
#include "titan_voice.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <vector>

namespace TitanMix
{
// The shield stays resident underneath Titan. Its effects have their own
// native gain, separate from music and the overlay combat bus.
struct StageEffects
{
    float gain = 1.f, menuTail = 0.f;
    float update(float delta, bool fighting, bool menu)
    {
        const float dt = std::clamp(delta, 0.f, .05f);
        if (menu)
        {
            menuTail = .33f;
            gain = 1.f; // Pass the first menu click and the confirm/cancel tail.
        }
        else
        {
            menuTail = std::max(0.f, menuTail - dt);
            const bool quieter = fighting && menuTail <= 0.f;
            gain = std::clamp(gain + (quieter ? -dt / .46f : dt / .32f), 0.f, 1.f);
        }
        return gain * gain * (3.f - 2.f * gain);
    }
};

// Normal clips are stereo. Shield references carry front L/R and rear L/R
// at the guest's 48 kHz output rate. The center and LFE tracks are silent.
// The audio callback owns the cursors. Clip memory stays alive across attempts.
class Bus
{
    struct Sound
    {
        const short *data;
        size_t remaining;
        float l, r;
        bool voice, shield;
    };
    std::array<Sound, 48> active{};
    unsigned count = 0;
    // A held boost owns one start/loop pair. These buffers live
    // in the immutable stage bank and use the same clock as the dry mix.
    struct BoostVoice
    {
        const short *cursor{}, *loop{};
        size_t remaining{}, repeat{};
        float gain{};
        int remainingFade{}, release{};
        bool shield{};
    } boost{}, jet{}, tail{}, jetTail{};
    bool held = false; // Flight edges and clear() are owned by the gameplay thread.
    // Shield cue 74 has release times of 460 ms and 630 ms at 48 kHz.
    static void fade(BoostVoice &v)
    {
        if (v.remaining && !v.remainingFade) v.remainingFade=v.release;
    }
    static void sampleBoost(BoostVoice &v, float *shield)
    {
        if (!v.remaining) return;
        float w = v.gain;
        if (v.remainingFade > 0) w *= float(v.remainingFade) / v.release;
        const unsigned stride = v.shield ? 4 : 2;
        for (unsigned i=0; i<stride; ++i) shield[i] += v.cursor[i]*w;
        v.cursor += stride;
        if (!--v.remaining)
        {
            v.cursor=v.loop;
            v.remaining=v.repeat;
        }
        if (v.remainingFade > 0 && --v.remainingFade == 0) v={};
    }
    std::mutex guard;
    float limiter = 1.f, duck = 1.f;
    static constexpr int ReleaseSamples = 48000 * 3 / 10;
    int releaseLeft = -1;

    // Link all channels and reserve 1 dB of sample headroom. Run the
    // same detector on both sides of the last shield hit, even before
    // there are any Titan voices to add.
    void limit(float *out, unsigned channels)
    {
        float peak=0;
        for (unsigned c=0; c<channels; ++c) peak=std::max(peak,std::abs(out[c]));
        limiter+=(1.f-limiter)*.00052f;
        if (peak*limiter>.89125f) limiter=.89125f/peak;
        for (unsigned c=0; c<channels; ++c) out[c]*=limiter;
    }

public:
    // Start once, while the scene is still mixing, before the checkpoint
    // or Results clears the clip bank. Short clips still end on their own.
    void fadeOut()
    {
        std::lock_guard lock(guard);
        if (releaseLeft < 0) releaseLeft = ReleaseSamples;
    }
    void clear(bool resetOutput = true)
    {
        std::lock_guard lock(guard);
        count = 0;
        releaseLeft = -1;
        boost=jet=tail=jetTail={};
        held = false;
        duck = 1.f;
        if (resetOutput) limiter = 1.f;
    }
    // Share one flight sound across Gaia, Dragoon and all Phoenix routes.
    // Drive it from the same effective state as the native boost emitter.
    void flightBoost(bool requested, const Bank &bank)
    {
        if (requested == held) return;
        std::lock_guard lock(guard);
        held = requested;
        if (!held)
        {
            fade(boost); fade(jet);
            return;
        }
        tail=boost; jetTail=jet;
        fade(tail); fade(jetTail);
        boost=jet={};
        auto start = bank.find("shield/boost"), loop = bank.find("shield/boostLoop");
        if (start != bank.end() && loop != bank.end() &&
            !start->second.empty() && !loop->second.empty() &&
            start->second.size()%4==0 && loop->second.size()%4==0)
        {
            // Both native player cues are already mixed at unit Effects volume.
            boost={start->second.data(),loop->second.data(),start->second.size()/4,
                loop->second.size()/4,1.f/32768.f,0,22080,true};
            return;
        }
        // Older packs contain the two dry layers of cue 74 only.
        start=bank.find("boost");
        loop=bank.find("boostLoop");
        auto shot=bank.find("boostJet");
        if (start==bank.end() || loop==bank.end() || shot==bank.end()) return;
        boost={start->second.data(),loop->second.data(),start->second.size()/2,
            loop->second.size()/2,.56f/32768.f,0,22080,false};
        jet={shot->second.data(),nullptr,shot->second.size()/2,0,.60f/32768.f,0,30240,false};
    }
    void trigger(const std::vector<short> &clip, float gain, float balance, bool voice, bool shield = false)
    {
        const unsigned stride = shield ? 4 : 2;
        if (clip.size() < stride || clip.size() % stride) return;
        std::lock_guard lock(guard);
        if (voice)
        {
            for (unsigned i=0; i<count;)
            {
                if (active[i].voice)
                    active[i] = active[--count];
                else
                    ++i;
            }
        }
        if (count == active.size()) return;
        float pan = std::clamp(balance, -1.f, 1.f);
        gain /= 32768.f;
        active[count++] = {clip.data(), clip.size()/stride, gain*(1.f-std::max(0.f,pan)),
                           gain*(1.f+std::min(0.f,pan)), voice, shield};
    }
    void mix(float *out, size_t frames, unsigned channels, float effects, bool playClips = true)
    {
        // Never allocate, read files or wait behind a gameplay thread here.
        std::unique_lock lock(guard, std::try_to_lock);
        if (!lock || channels < 2) return;
        if (!playClips)
        {
            for (size_t f=0; f<frames; ++f, out+=channels) limit(out,channels);
            return;
        }
        for (size_t f=0; f<frames; ++f, out+=channels)
        {
            float left=0, right=0, voiceL=0, voiceR=0;
            float shield[4]{};
            sampleBoost(boost,shield);
            sampleBoost(jet,shield);
            sampleBoost(tail,shield);
            sampleBoost(jetTail,shield);
            bool voiced=false;
            for (unsigned i=0; i<count;)
            {
                auto &s=active[i];
                if (s.shield)
                {
                    shield[0]+=s.data[0]*s.l;
                    shield[1]+=s.data[1]*s.r;
                    shield[2]+=s.data[2]*s.l;
                    shield[3]+=s.data[3]*s.r;
                }
                else if (s.voice)
                {
                    voiced=true;
                    voiceL+=s.data[0]*s.l;
                    voiceR+=s.data[1]*s.r;
                }
                else
                {
                    left+=s.data[0]*s.l;
                    right+=s.data[1]*s.r;
                }
                s.data+=s.shield ? 4 : 2;
                if (!--s.remaining)
                    active[i]=active[--count];
                else
                    ++i;
            }
            // Release only the added voices and effects. Restore the dry
            // music underneath them even if a boost or voice was active.
            float weight = 1.f;
            if (releaseLeft >= 0)
            {
                const float a = float(releaseLeft) / ReleaseSamples;
                weight = a*a*(3.f-2.f*a);
                if (releaseLeft) --releaseLeft;
            }
            // Gentle 8 ms attack, 140 ms release, no ducking with SFX muted.
            float target = voiced ? 1.f - .18f*std::clamp(effects,0.f,1.f) : 1.f;
            duck += (target-duck) * (target<duck ? .0026f : .000149f);
            const float dry = 1.f + (duck - 1.f)*weight;
            for (unsigned c=0; c<channels; ++c) out[c] *= dry;
            // Native shield effects do not get an extra gain or voice duck.
            // Use the same rear-channel fold as XAudioSubmitFrame in stereo.
            const unsigned rear = channels >= 6 ? 4 : 0;
            out[0] += (voiceL + left*duck + shield[0]) * effects * weight;
            out[1] += (voiceR + right*duck + shield[1]) * effects * weight;
            out[rear] += shield[2] * effects * weight;
            out[rear+1] += shield[3] * effects * weight;
            limit(out,channels);
        }
    }
};
}
