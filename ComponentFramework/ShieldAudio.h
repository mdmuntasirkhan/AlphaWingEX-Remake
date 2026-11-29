#pragma once
// ShieldAudio: the sounds of the shield, in step with ShieldFx (the electricity).
//
//   Shield opens             -> ShieldUseLinear starts. If the shield was already partly used, it starts that far into the sound.
//   Passing 90 percent used  -> Electricity starts on its own pipe (second warning phase) and keeps going to the end.
//   A hit that jumps the use -> the sounds jump to the new position, so they keep matching the shield.
//   Shield turned off by hand-> both sounds stop.
//   Shield runs out          -> ShieldUseLinear stops, Electricity rings out.
//
// Explode.wav is NOT used here. It is kept for the heat (the overheat).
//
// The wav files are converted when they load (any sample rate, mono or stereo), because the audio pipes are stereo 16 bit 44100.
// Electricity.wav is mono 48000, so without the conversion it would play at the wrong speed and pitch.
//
// This helper uses two pipes of its own. Pick pipe numbers that nothing else plays on, so stopping a sound never cuts another one.
//
// Usage:
//    shieldAudio.OnCreate(pipeLinear, pipeElectric, lateDrainRate);     // pipes from soundManager->GetSFXPipe(n)
//    shieldAudio.Update(usage01, active, sfxVolume);                    // every frame, usage = 1 - Player::GetShieldChargeFraction()
//    shieldAudio.OnDestroy();
#include <SDL.h>
#include <SDL3/SDL_audio.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include "ShieldFx.h"

class ShieldAudio {
public:
    // Tuning knobs
    static constexpr float kShieldSeconds = 10.0f;    // how long a full shield lasts (same as Player shieldDuration)
    static constexpr float kLinearGain    = 1.0f;     // loudness of each clip (1.0 = as it is in the file)
    static constexpr float kElectricGain  = 2.5f;     // Electricity.wav is quiet in the file (peak about -16 dB), so it is lifted
    static constexpr float kJumpMinimum   = 0.03f;    // a jump in use bigger than this counts as a hit on the shield

    // lateDrainRate is the same number the player uses for the last 20 percent of the shield (1.0 = no slowdown)
    bool OnCreate(SDL_AudioStream* linearPipe, SDL_AudioStream* electricPipe, float lateDrainRate) {
        pipeLinear = linearPipe;
        pipeElectric = electricPipe;
        lateRate = std::max(0.05f, lateDrainRate);
        const bool ok1 = Load("audio/sfx/ShieldUseLinear.wav", kLinearGain, linear);
        const bool ok2 = Load("audio/sfx/Electricity.wav", kElectricGain, electric);
        return ok1 && ok2;
    }

    void OnDestroy() {
        StopAll();
        Free(linear); Free(electric);
        pipeLinear = pipeElectric = nullptr;
    }

    // usage is 0 to 1 (how much of the shield is used). Call every frame.
    void Update(float usage, bool active, float volume) {
        const float u = std::min(1.0f, std::max(0.0f, usage));
        if (pipeLinear)   SDL_SetAudioStreamGain(pipeLinear, volume);
        if (pipeElectric) SDL_SetAudioStreamGain(pipeElectric, volume);

        if (active && !wasActive) {                                         // the shield opens
            if (pipeElectric) SDL_ClearAudioStream(pipeElectric);
            StartLinear(u);
            if (u >= ShieldFx::kTier3) StartElectric(u);
        }
        if (!active && wasActive) {                                         // the shield closes
            const bool expired = (u >= 0.995f || prevU >= 0.995f);
            if (pipeLinear) SDL_ClearAudioStream(pipeLinear);
            if (!expired && pipeElectric) SDL_ClearAudioStream(pipeElectric);   // when it ran out, Electricity rings out
        }
        if (active && wasActive) {
            const bool crossed = (prevU < ShieldFx::kTier3 && u >= ShieldFx::kTier3);
            const bool jumped  = (u - prevU > kJumpMinimum);                // the shield took a hit: follow the new use
            if (jumped) StartLinear(u);
            if ((crossed || jumped) && u >= ShieldFx::kTier3) StartElectric(u);
        }
        prevU = u;
        wasActive = active;
    }

private:
    struct Clip { Uint8* data = nullptr; Uint32 length = 0; };
    static constexpr int kBytesPerSecond = 44100 * 2 * 2;      // stereo, 16 bit, 44100 (the format of the pipes)

    Clip linear, electric;
    SDL_AudioStream* pipeLinear = nullptr;
    SDL_AudioStream* pipeElectric = nullptr;
    float lateRate = 1.0f;
    float prevU = 0.0f;
    bool  wasActive = false;

    static void Free(Clip& c) { if (c.data) SDL_free(c.data); c.data = nullptr; c.length = 0; }

    // Load a wav, convert it to stereo 16 bit 44100 and apply the gain
    static bool Load(const char* file, float gain, Clip& out) {
        SDL_AudioSpec src;
        Uint8* srcData = nullptr;
        Uint32 srcLen = 0;
        if (!SDL_LoadWAV(file, &src, &srcData, &srcLen)) {
            std::cout << "ShieldAudio: could not load " << file << "\n";
            return false;
        }
        SDL_AudioSpec dst;
        dst.format = SDL_AUDIO_S16;
        dst.channels = 2;
        dst.freq = 44100;
        Uint8* dstData = nullptr;
        int dstLen = 0;
        const bool ok = SDL_ConvertAudioSamples(&src, srcData, (int)srcLen, &dst, &dstData, &dstLen);
        SDL_free(srcData);
        if (!ok || !dstData) {
            std::cout << "ShieldAudio: could not convert " << file << "\n";
            return false;
        }
        Sint16* s = reinterpret_cast<Sint16*>(dstData);
        const int count = dstLen / 2;
        if (gain != 1.0f)
            for (int i = 0; i < count; i++)
                s[i] = (Sint16)std::max(-32768.0f, std::min(32767.0f, (float)s[i] * gain));
        out.data = dstData;
        out.length = (Uint32)dstLen;
        return true;
    }

    // Clear the pipe, then play the clip from "seconds" into it
    static void Play(const Clip& c, SDL_AudioStream* pipe, float seconds) {
        if (!pipe || !c.data) return;
        Uint32 offset = (Uint32)(std::max(0.0f, seconds) * (float)kBytesPerSecond);
        offset -= offset % 4;                                // stay on a whole stereo sample
        SDL_ClearAudioStream(pipe);
        if (offset >= c.length) return;
        if (!SDL_PutAudioStreamData(pipe, c.data + offset, (int)(c.length - offset)))
            std::cout << "ShieldAudio: could not play a shield sound\n";
    }

    // Seconds since the shield opened from full, counting the slower last 20 percent
    float Elapsed(float u) const {
        const float a = ShieldFx::kTier2;
        if (u <= a) return u * kShieldSeconds;
        return a * kShieldSeconds + (u - a) * kShieldSeconds / lateRate;
    }

    void StartLinear(float u)   { Play(linear, pipeLinear, Elapsed(u)); }
    void StartElectric(float u) { Play(electric, pipeElectric, Elapsed(u) - Elapsed(ShieldFx::kTier3)); }
    void StopAll() {
        if (pipeLinear)   SDL_ClearAudioStream(pipeLinear);
        if (pipeElectric) SDL_ClearAudioStream(pipeElectric);
    }
};
