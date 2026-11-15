#pragma once
#include <cstdint>
#include <string>
#include <vector>

class Blowfish {
public:
    Blowfish();
    void setKey(const std::vector<uint8_t>& key);
    void decryptBlock(uint8_t block[8]) const;
    void encryptBlock(uint8_t block[8]) const;

private:
    uint32_t F(uint32_t x) const;
    uint32_t P[18];
    uint32_t S[4][256];
};

// Decrypts the original Arcade Lines ".fpl" container:
//   "enc10" + custom-base64( Blowfish-ECB(blocks) )
// The key is the one embedded in the original game executable.
std::vector<uint8_t> decryptFpl(const std::vector<uint8_t>& raw,
                                const std::string& key = "fAHva25Azeq977Za1H25iZaNW26yYzN2");

// Inverse of decryptFpl, used by the oracle harness to build a modified level
// copy without touching the registered install.
std::vector<uint8_t> encryptFpl(const std::vector<uint8_t>& plain,
                                const std::string& key = "fAHva25Azeq977Za1H25iZaNW26yYzN2");

// Exposed for the asset-import tool / tests.
std::vector<uint8_t> customBase64Decode(const std::string& text);
std::string customBase64Encode(const std::vector<uint8_t>& data);
