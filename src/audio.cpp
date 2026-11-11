#include "audio.h"

#include <libopenmpt/libopenmpt.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>

namespace {
bool audioDebug() {
    static const bool enabled = std::getenv("ARCADELINES_DEBUG_AUDIO") != nullptr;
    return enabled;
}
} // namespace

Audio::~Audio() {
    shutdown();
}

bool Audio::init(const Assets& assets) {
    assets_ = &assets;
    musicHeard_ = false;
    debugMixLogged_ = false;

    // Load the soundtrack before touching the device.  A missing audio device
    // must not hide a decoder or asset problem, and vice versa.
    if (!assets.musicData().empty()) {
        try {
            music_ = std::make_unique<openmpt::module>(assets.musicData());
            music_->set_repeat_count(-1);
            if (audioDebug()) {
                std::fprintf(stderr,
                             "[audio] music loaded: %zu bytes, %.1f s, %d channels\n",
                             assets.musicData().size(),
                             music_->get_duration_seconds(),
                             int(music_->get_num_channels()));
                // Prove the decoder produces samples even when the device is
                // unavailable (dummy driver, headless tests).  Cosmic.XM opens
                // with a short silent lead-in, so probe a few seconds in.
                std::vector<float> probe(2048 * 2, 0.0f);
                music_->set_position_seconds(5.0);
                const size_t got = music_->read_interleaved_stereo(48000, 2048, probe.data());
                float peak = 0.0f;
                for (size_t i = 0; i < got * 2; ++i) peak = std::max(peak, std::fabs(probe[i]));
                std::fprintf(stderr, "[audio] decoder probe at 5s: %zu frames, peak %.4f\n", got, peak);
                music_->set_position_seconds(0.0);
            }
        } catch (const std::exception& e) {
            music_.reset();
            if (audioDebug()) std::fprintf(stderr, "[audio] music load failed: %s\n", e.what());
        } catch (...) {
            music_.reset();
            if (audioDebug()) std::fprintf(stderr, "[audio] music load failed: unknown exception\n");
        }
    } else if (audioDebug()) {
        std::fprintf(stderr, "[audio] no music data (Cosmic.XM missing or empty)\n");
    }

    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_F32;
    spec.channels = 2;
    spec.freq = 48000;

    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, callback, this);
    if (!stream_) {
        if (audioDebug()) {
            std::fprintf(stderr, "[audio] device open failed: %s\n", SDL_GetError());
        }
        return false;
    }

    SDL_ResumeAudioStreamDevice(stream_);
    if (audioDebug()) {
        std::fprintf(stderr, "[audio] device open: 48000 Hz stereo f32\n");
    }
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
        if (audioDebug() && !musicHeard_.load() && got > 0) {
            float peak = 0.0f;
            for (size_t i = 0; i < got * 2; ++i) peak = std::max(peak, std::fabs(music[i]));
            if (peak > 0.0001f) {
                musicHeard_ = true;
                std::fprintf(stderr, "[audio] first music samples: %zu frames, peak %.4f, volume %.2f\n",
                             got, peak, double(mv));
            }
        }
    }

    const float sv = sfxVolume_.load();
    if (audioDebug() && !debugMixLogged_.exchange(true)) {
        std::fprintf(stderr, "[audio] mixer running: music=%s musicVolume=%.2f sfxVolume=%.2f\n",
                     music_ ? "yes" : "no", double(musicVolume_.load()), double(sv));
    }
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
