#pragma once
#include "assets.h"

#include <libopenmpt/libopenmpt.hpp>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>

class Audio {
public:
    Audio() = default;
    ~Audio();

    bool init(const Assets& assets);
    void shutdown();
    void setPaused(bool paused);

    void play(const std::string& name, float volume = 1.0f);
    void setMusicVolume(float v) { musicVolume_.store(v); }
    void setSfxVolume(float v) { sfxVolume_.store(v); }
    float musicVolume() const { return musicVolume_.load(); }
    float sfxVolume() const { return sfxVolume_.load(); }
    bool enabled() const { return stream_ != nullptr; }
    bool hasMusic() const { return music_ != nullptr; }

private:
    // The audio callback must not allocate or take a lock.  Gameplay pushes
    // short play requests through a single-producer/single-consumer ring; the
    // callback drains them into a fixed voice table and mixes into a
    // preallocated scratch buffer.
    static constexpr int kMaxVoices = 64;
    static constexpr int kRequestCapacity = 128; // power of two
    static constexpr int kMixFrames = 2048;

    struct Voice {
        const SoundData* sound = nullptr;
        double pos = 0;
        float volume = 1.0f;
    };

    struct PlayRequest {
        const SoundData* sound = nullptr;
        float volume = 1.0f;
    };

    static void SDLCALL callback(void* userdata, SDL_AudioStream* stream, int additional, int total);
    void drainRequests();
    void mix(float* out, int frames);

    SDL_AudioStream* stream_ = nullptr;
    const Assets* assets_ = nullptr;
    std::unique_ptr<openmpt::module> music_;

    // Owned by the audio thread.
    std::array<Voice, kMaxVoices> voices_{};
    int voiceCount_ = 0;
    std::array<float, kMixFrames * 2> mixBuffer_{};

    // SPSC ring written by play(), drained by the callback.
    std::array<PlayRequest, kRequestCapacity> requests_{};
    std::atomic<uint32_t> requestWrite_{0};
    std::atomic<uint32_t> requestRead_{0};

    std::atomic<float> musicVolume_{0.55f};
    std::atomic<float> sfxVolume_{0.85f};
    std::atomic<bool> musicHeard_{false};
    std::atomic<bool> debugMixLogged_{false};
};
