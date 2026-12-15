// Small helper for the live-oracle harness.
//
// The original stores levels in encrypted ".fpl" containers:
//   "enc10" + custom-base64( Blowfish-ECB(blocks) )
// Decrypt/encrypt a level, or copy one with selected XML attributes patched.
// This is used to build a throw-away install copy with a high special-piece
// probability so the oracle can record a propeller/dynamite dissolve without
// touching the registered install.
//
// Build (from the repo root):
//   . tools/build-env.sh
//   g++ -std=c++20 -Isrc tools/fpl_tool.cpp src/blowfish.cpp -o build/fpl_tool
//
// Usage:
//   build/fpl_tool decrypt <in.fpl> <out.xml>
//   build/fpl_tool encrypt <in.xml> <out.fpl>
//   build/fpl_tool patch   <in.fpl> <out.fpl> i_propellerprob=100 i_dynamiteprob=100
#include "blowfish.h"

#include <cctype>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {

std::vector<uint8_t> readAll(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        std::cerr << "cannot read " << path << "\n";
        std::exit(2);
    }
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {});
}

void writeAll(const std::string& path, const std::vector<uint8_t>& data) {
    std::ofstream f(path, std::ios::binary);
    if (!f) {
        std::cerr << "cannot write " << path << "\n";
        std::exit(2);
    }
    f.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
    f.flush();
    if (!f) {
        std::cerr << "failed while writing " << path << "\n";
        std::exit(2);
    }
}

bool replaceAttr(std::string& xml, const std::string& key, const std::string& value) {
    if (value.find('"') != std::string::npos ||
        value.find('<') != std::string::npos ||
        value.find('>') != std::string::npos) {
        return false;
    }
    const std::string needle = key + "=\"";
    size_t p = 0;
    while ((p = xml.find(needle, p)) != std::string::npos) {
        if (p == 0 || std::isspace(static_cast<unsigned char>(xml[p - 1]))) {
            p += needle.size();
            const size_t e = xml.find('"', p);
            if (e == std::string::npos) return false;
            xml.replace(p, e - p, value);
            return true;
        }
        p += 1;
    }
    return false;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "usage:\n"
                     "  fpl_tool decrypt <in.fpl> <out.xml>\n"
                     "  fpl_tool encrypt <in.xml> <out.fpl>\n"
                     "  fpl_tool patch   <in.fpl> <out.fpl> key=value [key=value...]\n";
        return 2;
    }

    const std::string mode = argv[1];
    const std::string in = argv[2];
    const std::string out = argv[3];

    if (mode == "decrypt") {
        const std::vector<uint8_t> plain = decryptFpl(readAll(in));
        if (plain.empty()) {
            std::cerr << "not a valid enc10 container\n";
            return 1;
        }
        writeAll(out, plain);
        return 0;
    }
    if (mode == "encrypt") {
        writeAll(out, encryptFpl(readAll(in)));
        return 0;
    }
    if (mode == "patch") {
        std::vector<uint8_t> plain = decryptFpl(readAll(in));
        if (plain.empty()) {
            std::cerr << "not a valid enc10 container\n";
            return 1;
        }
        std::string xml(plain.begin(), plain.end());
        for (int i = 4; i < argc; ++i) {
            std::string kv = argv[i];
            const size_t eq = kv.find('=');
            if (eq == std::string::npos) {
                std::cerr << "expected key=value: " << kv << "\n";
                return 2;
            }
            const std::string key = kv.substr(0, eq);
            const std::string value = kv.substr(eq + 1);
            if (!replaceAttr(xml, key, value)) {
                std::cerr << "attribute not found: " << key << "\n";
                return 1;
            }
        }
        writeAll(out, encryptFpl(std::vector<uint8_t>(xml.begin(), xml.end())));
        return 0;
    }

    std::cerr << "unknown mode: " << mode << "\n";
    return 2;
}
