#include "audio.h"

#include <libopenmpt/libopenmpt.hpp>

#include <algorithm>
#include <cmath>

Audio::~Audio() {
    shutdown();
}

bool Audio::init(const Assets& assets) {
    assets_ = &assets;
    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_F32;
    spec.channels = 2;
    spec.freq = 48000;

    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, callback, this);
    if (!stream_) return false;

    if (!assets.musicData().empty()) {
        try {
            music_ = std::make_unique<openmpt::module>(assets.musicData());
            music_->set_repeat_count(-1);
        } catch (...) {
            music_.reset();
        }
    }

    SDL_ResumeAudioStreamDevice(stream_);
    return true;
}

void Audio::shutdown() {
    if (stream_) {
        SDL_DestroyAudioStream(stream_);
        stream_ = nullptr;
    }
    music_.reset();
    voices_.clear();
}

void Audio::play(const std::string& name, float volume) {
    if (!assets_) return;
    const SoundData* s = assets_->sound(name);
    if (!s || s->pcm.empty()) return;
    std::lock_guard<std::mutex> lock(mutex_);
    if (voices_.size() > 48) voices_.erase(voices_.begin());
    voices_.push_back(Voice{s, 0.0, volume});
}

void SDLCALL Audio::callback(void* userdata, SDL_AudioStream* stream, int additional, int total) {
    (void)total;
    Audio* self = static_cast<Audio*>(userdata);
    if (!self || additional <= 0) return;
    const int frames = additional / (int(sizeof(float)) * 2);
    if (frames <= 0) return;

    std::vector<float> buffer(size_t(frames) * 2, 0.0f);
    self->mix(buffer.data(), frames);
    SDL_PutAudioStreamData(stream, buffer.data(), int(buffer.size() * sizeof(float)));
}

void Audio::mix(float* out, int frames) {
    std::fill(out, out + size_t(frames) * 2, 0.0f);

    if (music_) {
        std::vector<float> music(size_t(frames) * 2, 0.0f);
        const size_t got = music_->read_interleaved_stereo(48000, size_t(frames), music.data());
        const float mv = musicVolume_.load();
        for (size_t i = 0; i < got * 2; ++i) out[i] += music[i] * mv;
    }

    const float sv = sfxVolume_.load();
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto it = voices_.begin(); it != voices_.end();) {
        const SoundData* s = it->sound;
        if (!s || s->pcm.empty()) {
            it = voices_.erase(it);
            continue;
        }
        const double step = double(s->rate) / 48000.0;
        const size_t sampleCount = s->pcm.size() / 2;
        bool finished = false;
        for (int i = 0; i < frames; ++i) {
            const size_t idx = size_t(it->pos);
            if (idx + 1 >= sampleCount) {
                finished = true;
                break;
            }
            const double frac = it->pos - double(idx);
            const float l0 = s->pcm[idx * 2];
            const float r0 = s->pcm[idx * 2 + 1];
            const float l1 = s->pcm[(idx + 1) * 2];
            const float r1 = s->pcm[(idx + 1) * 2 + 1];
            out[i * 2] += (l0 + (l1 - l0) * float(frac)) * it->volume * sv;
            out[i * 2 + 1] += (r0 + (r1 - r0) * float(frac)) * it->volume * sv;
            it->pos += step;
        }
        if (finished) it = voices_.erase(it);
        else ++it;
    }

    for (int i = 0; i < frames * 2; ++i) {
        out[i] = std::clamp(out[i], -1.0f, 1.0f);
    }
}
