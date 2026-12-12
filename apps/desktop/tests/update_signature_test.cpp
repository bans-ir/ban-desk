// Verifies BanDesk update envelopes the way release signing produces them:
// an Ed25519 signature over the exact compact, key-sorted JSON payload.
// Uses a throwaway key generated here, never the release signing key.
#include <openssl/evp.h>

#include <cstdio>
#include <memory>
#include <string>

#include <nlohmann/json.hpp>

#include "updater/update_core.h"

namespace {

using Key = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;

Key GenerateKey() {
  EVP_PKEY* key = nullptr;
  std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)> context(
      EVP_PKEY_CTX_new_id(EVP_PKEY_ED25519, nullptr), EVP_PKEY_CTX_free);
  if (!context || EVP_PKEY_keygen_init(context.get()) != 1 ||
      EVP_PKEY_keygen(context.get(), &key) != 1)
    return Key(nullptr, EVP_PKEY_free);
  return Key(key, EVP_PKEY_free);
}

std::string Hex(const unsigned char* data, size_t size) {
  static const char* digits = "0123456789abcdef";
  std::string out;
  for (size_t i = 0; i < size; ++i) {
    out += digits[data[i] >> 4];
    out += digits[data[i] & 15];
  }
  return out;
}

std::string PublicHex(EVP_PKEY* key) {
  unsigned char raw[32];
  size_t size = sizeof(raw);
  if (EVP_PKEY_get_raw_public_key(key, raw, &size) != 1 || size != 32) return {};
  return Hex(raw, size);
}

std::string Sign(EVP_PKEY* key, const std::string& payload) {
  std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(),
                                                                  EVP_MD_CTX_free);
  unsigned char signature[64];
  size_t size = sizeof(signature);
  if (!context || EVP_DigestSignInit(context.get(), nullptr, nullptr, nullptr, key) != 1 ||
      EVP_DigestSign(context.get(), signature, &size,
                     reinterpret_cast<const unsigned char*>(payload.data()), payload.size()) != 1)
    return {};
  return Hex(signature, size);
}

std::string Payload(const std::string& version) {
  // Same field set and serialization as update_version_manifest.py:
  // json.dumps(..., sort_keys=True, separators=(",", ":")).
  const std::string filename = "crossdesk-linux-amd64-v" + version + ".deb";
  nlohmann::json payload = {
      {"filename", filename},
      {"platform", "linux-amd64"},
      {"schema", 1},
      {"sha256", std::string(64, 'a')},
      {"size", 1024},
      {"url", "https://remotedesk.bans.ir/" + filename},
      {"version", version},
  };
  return payload.dump();
}

std::string Envelope(const std::string& payload, const std::string& signature) {
  return nlohmann::json{{"payload", payload}, {"signature", signature}}.dump();
}

bool Accepts(const std::string& envelope, const std::string& public_key) {
  try {
    crossdesk::updater::VerifyEnvelope(envelope, public_key, "linux-amd64", "1.0.0");
    return true;
  } catch (const std::exception&) {
    return false;
  }
}

int failures = 0;
void Check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) ++failures;
}

}  // namespace

int main() {
  auto key = GenerateKey();
  auto other = GenerateKey();
  if (!key || !other) {
    std::printf("FAIL could not generate Ed25519 keys\n");
    return 1;
  }
  const auto public_key = PublicHex(key.get());
  const auto payload = Payload("1.0.1");
  const auto signature = Sign(key.get(), payload);

  Check(Accepts(Envelope(payload, signature), public_key),
        "signed newer package is accepted");

  std::string tampered = payload;
  tampered.replace(tampered.find("1024"), 4, "2048");
  Check(!Accepts(Envelope(tampered, signature), public_key),
        "tampered payload is rejected");

  Check(!Accepts(Envelope(payload, Sign(other.get(), payload)), public_key),
        "signature from another key is rejected");

  const auto same = Payload("1.0.0");
  Check(!Accepts(Envelope(same, Sign(key.get(), same)), public_key),
        "package that is not newer is rejected");

  std::string foreign = payload;
  foreign.replace(foreign.find("remotedesk.bans.ir"), 18, "example.invalid000");
  Check(!Accepts(Envelope(foreign, Sign(key.get(), foreign)), public_key),
        "package from another download host is rejected");

  return failures == 0 ? 0 : 1;
}
