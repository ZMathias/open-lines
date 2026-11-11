#pragma once
#include "assets.h"

#include <libopenmpt/libopenmpt.hpp>

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class Audio {
public:
    Audio() = default;
    ~Audio();

    bool init(const Assets& assets);
    void shutdown();

    void play(const std::string& name, float volume = 1.0f);
    void setMusicVolume(float v) { musicVolume_.store(v); }
    void setSfxVolume(float v) { sfxVolume_.store(v); }
    float musicVolume() const { return musicVolume_.load(); }
    float sfxVolume() const { return sfxVolume_.load(); }
    bool enabled() const { return stream_ != nullptr; }
    bool hasMusic() const { return music_ != nullptr; }

private:
    struct Voice {
        const SoundData* sound = nullptr;
        double pos = 0;
        float volume = 1.0f;
    };

    static void SDLCALL callback(void* userdata, SDL_AudioStream* stream, int additional, int total);
    void mix(float* out, int frames);

    SDL_AudioStream* stream_ = nullptr;
    const Assets* assets_ = nullptr;
    std::unique_ptr<openmpt::module> music_;
    std::vector<Voice> voices_;
    std::mutex mutex_;
    std::atomic<float> musicVolume_{0.55f};
    std::atomic<float> sfxVolume_{0.85f};
    std::atomic<bool> musicHeard_{false};
    std::atomic<bool> debugMixLogged_{false};
};
