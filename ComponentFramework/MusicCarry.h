#pragma once
// MusicCarry.h
// The title theme (the Alpha Wing EX remix) on a music player that lives above the scenes.
//
// Why: every scene has its own SoundManager, and when the scene changes (the end credits going back to the title)
// that player is destroyed, so the music stopped and the new title started the theme again from silence.
// This player is made once, the first time it is used, and is never destroyed when a scene changes, so the theme
// keeps playing straight through the scene change, at the same spot and the same volume. Two copies of the song
// are queued at all times, so it keeps playing even while the next scene is loading.
//
// Usage (SceneGame):
//    MusicCarry::Start();          // starts the theme from the beginning, if it is not already playing
//    MusicCarry::Feed();           // every frame: queues the next copy before the music runs out (a seamless loop)
//    MusicCarry::SetGain(v);       // the volume (the music volume times the fade)
//    MusicCarry::Stop();           // when the game starts: the theme is gone
//    MusicCarry::IsPlaying();      // a new title checks this: if the theme is already playing, it carries on
// Header only, so the project file needs no new entry.

#include <SDL3/SDL.h>
#include <iostream>

namespace MusicCarry {

    struct State {
        bool              tried   = false;
        SDL_AudioDeviceID device  = 0;
        SDL_AudioStream*  stream  = nullptr;
        Uint8*            buffer  = nullptr;
        Uint32            length  = 0;
        bool              playing = false;
    };
    inline State& S() { static State s; return s; }

    // opens its own audio device and loads the song once (the first time it is needed)
    inline bool Ready() {
        State& s = S();
        if (s.tried) return s.stream != nullptr && s.buffer != nullptr;
        s.tried = true;
        SDL_AudioSpec spec{};
        if (!SDL_LoadWAV("audio/music/AlphaWing-MainTheme.wav", &spec, &s.buffer, &s.length)) {
            std::cout << "MusicCarry: the title theme did not load\n";
            s.buffer = nullptr;
            return false;
        }
        s.device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
        if (!s.device) { std::cout << "MusicCarry: no audio device\n"; return false; }
        SDL_AudioSpec out{};
        if (!SDL_GetAudioDeviceFormat(s.device, &out, nullptr)) out = spec;
        s.stream = SDL_CreateAudioStream(&spec, &out);   // the song's own format in, the device's format out
        if (!s.stream) return false;
        if (!SDL_BindAudioStream(s.device, s.stream)) return false;
        SDL_SetAudioStreamGain(s.stream, 0.0f);
        return true;
    }

    inline bool IsPlaying() { return S().playing; }

    inline void Start() {
        if (!Ready()) return;
        State& s = S();
        if (s.playing) return;
        SDL_ClearAudioStream(s.stream);
        SDL_PutAudioStreamData(s.stream, s.buffer, (int)s.length);
        SDL_PutAudioStreamData(s.stream, s.buffer, (int)s.length);
        s.playing = true;
    }

    inline void Feed() {
        State& s = S();
        if (!s.playing || !s.stream) return;
        if (SDL_GetAudioStreamQueued(s.stream) < (int)s.length)
            SDL_PutAudioStreamData(s.stream, s.buffer, (int)s.length);
    }

    inline void SetGain(float g) {
        State& s = S();
        if (s.stream) SDL_SetAudioStreamGain(s.stream, g < 0.0f ? 0.0f : g);
    }

    inline void Stop() {
        State& s = S();
        if (!s.playing) return;
        if (s.stream) { SDL_ClearAudioStream(s.stream); SDL_SetAudioStreamGain(s.stream, 0.0f); }
        s.playing = false;
    }
}
