#include "blowfish.h"
#include "blowfish_tables.h"

#include <cstring>

Blowfish::Blowfish() {
    setKey({});
}

uint32_t Blowfish::F(uint32_t x) const {
    const uint32_t a = (x >> 24) & 0xff;
    const uint32_t b = (x >> 16) & 0xff;
    const uint32_t c = (x >> 8) & 0xff;
    const uint32_t d = x & 0xff;
    return ((S[0][a] + S[1][b]) ^ S[2][c]) + S[3][d];
}

void Blowfish::setKey(const std::vector<uint8_t>& key) {
    std::memcpy(P, BF_P, sizeof(P));
    std::memcpy(S, BF_S, sizeof(S));

    if (!key.empty()) {
        size_t j = 0;
        for (int i = 0; i < 18; ++i) {
            uint32_t data = 0;
            for (int k = 0; k < 4; ++k) {
                data = (data << 8) | key[j];
                j = (j + 1) % key.size();
            }
            P[i] ^= data;
        }
    }

    uint32_t l = 0, r = 0;
    auto encrypt = [&]() {
        for (int i = 0; i < 16; ++i) {
            l ^= P[i];
            r ^= F(l);
            std::swap(l, r);
        }
        std::swap(l, r);
        r ^= P[16];
        l ^= P[17];
    };

    for (int i = 0; i < 18; i += 2) {
        encrypt();
        P[i] = l;
        P[i + 1] = r;
    }
    for (int box = 0; box < 4; ++box) {
        for (int i = 0; i < 256; i += 2) {
            encrypt();
            S[box][i] = l;
            S[box][i + 1] = r;
        }
    }
}

void Blowfish::encryptBlock(uint8_t block[8]) const {
    auto load = [](const uint8_t* p) {
        return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
               (uint32_t(p[2]) << 8) | uint32_t(p[3]);
    };
    auto store = [](uint8_t* p, uint32_t v) {
        p[0] = uint8_t(v >> 24);
        p[1] = uint8_t(v >> 16);
        p[2] = uint8_t(v >> 8);
        p[3] = uint8_t(v);
    };

    uint32_t l = load(block);
    uint32_t r = load(block + 4);
    for (int i = 0; i < 16; ++i) {
        l ^= P[i];
        r ^= F(l);
        std::swap(l, r);
    }
    std::swap(l, r);
    r ^= P[16];
    l ^= P[17];

    store(block, l);
    store(block + 4, r);
}

void Blowfish::decryptBlock(uint8_t block[8]) const {
    auto load = [](const uint8_t* p) {
        return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
               (uint32_t(p[2]) << 8) | uint32_t(p[3]);
    };
    auto store = [](uint8_t* p, uint32_t v) {
        p[0] = uint8_t(v >> 24);
        p[1] = uint8_t(v >> 16);
        p[2] = uint8_t(v >> 8);
        p[3] = uint8_t(v);
    };

    uint32_t l = load(block);
    uint32_t r = load(block + 4);

    for (int i = 17; i >= 2; --i) {
        l ^= P[i];
        r ^= F(l);
        std::swap(l, r);
    }
    std::swap(l, r);
    r ^= P[1];
    l ^= P[0];

    store(block, l);
    store(block + 4, r);
}

namespace {
const char kAlphabet[] = "+-0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

int b64Value(char c) {
    if (c == '+') return 0;
    if (c == '-') return 1;
    if (c >= '0' && c <= '9') return c - '0' + 2;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 12;
    if (c >= 'a' && c <= 'z') return c - 'a' + 38;
    return -1;
}
} // namespace

std::vector<uint8_t> customBase64Decode(const std::string& text) {
    std::string s;
    s.reserve(text.size());
    for (char c : text) {
        if (b64Value(c) >= 0) s.push_back(c);
    }

    std::vector<uint8_t> out;
    out.reserve(s.size() * 3 / 4 + 3);
    for (size_t i = 0; i < s.size(); i += 4) {
        int v[4] = {0, 0, 0, 0};
        const size_t n = std::min<size_t>(4, s.size() - i);
        for (size_t k = 0; k < n; ++k) v[k] = b64Value(s[i + k]);
        if (n >= 2) out.push_back(uint8_t((v[0] << 2) | (v[1] >> 4)));
        if (n >= 3) out.push_back(uint8_t(((v[1] & 0x0f) << 4) | (v[2] >> 2)));
        if (n >= 4) out.push_back(uint8_t(((v[2] & 0x03) << 6) | v[3]));
    }
    return out;
}

std::string customBase64Encode(const std::vector<uint8_t>& data) {
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4);
    for (size_t i = 0; i < data.size(); i += 3) {
        const size_t n = std::min<size_t>(3, data.size() - i);
        const uint8_t b0 = data[i];
        const uint8_t b1 = n > 1 ? data[i + 1] : 0;
        const uint8_t b2 = n > 2 ? data[i + 2] : 0;
        out.push_back(kAlphabet[b0 >> 2]);
        out.push_back(kAlphabet[((b0 & 0x03) << 4) | (b1 >> 4)]);
        if (n > 1) out.push_back(kAlphabet[((b1 & 0x0f) << 2) | (b2 >> 6)]);
        if (n > 2) out.push_back(kAlphabet[b2 & 0x3f]);
    }
    return out;
}

std::vector<uint8_t> encryptFpl(const std::vector<uint8_t>& plain, const std::string& key) {
    std::vector<uint8_t> data = plain;
    const uint8_t pad = uint8_t(8 - (data.size() % 8));
    data.insert(data.end(), pad, pad);

    Blowfish bf;
    bf.setKey(std::vector<uint8_t>(key.begin(), key.end()));
    for (size_t i = 0; i + 8 <= data.size(); i += 8) {
        bf.encryptBlock(data.data() + i);
    }
    const std::string text = std::string("enc10") + customBase64Encode(data);
    return std::vector<uint8_t>(text.begin(), text.end());
}

std::vector<uint8_t> decryptFpl(const std::vector<uint8_t>& raw, const std::string& key) {
    std::string text(raw.begin(), raw.end());
    if (text.rfind("enc10", 0) == 0) text = text.substr(5);
    else return {};

    std::vector<uint8_t> data = customBase64Decode(text);
    if (data.empty() || (data.size() % 8) != 0) return {};

    Blowfish bf;
    bf.setKey(std::vector<uint8_t>(key.begin(), key.end()));

    for (size_t i = 0; i + 8 <= data.size(); i += 8) {
        bf.decryptBlock(data.data() + i);
    }

    const uint8_t pad = data.back();
    if (pad < 1 || pad > 8 || pad > data.size()) return {};
    for (size_t i = data.size() - pad; i < data.size(); ++i) {
        if (data[i] != pad) return {};
    }
    data.resize(data.size() - pad);
    return data;
}
