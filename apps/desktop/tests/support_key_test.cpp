#include <openssl/evp.h>
#include <openssl/pem.h>

#include <array>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>

#include "gui/runtime/support_key.h"

using namespace crossdesk;

namespace {
int failures = 0;
void Check(bool ok, const char* what) {
  if (!ok) {
    std::cerr << "FAIL: " << what << "\n";
    ++failures;
  }
}

std::string Hex(const uint8_t* data, size_t size) {
  static constexpr char digits[] = "0123456789abcdef";
  std::string out;
  for (size_t i = 0; i < size; ++i) {
    out += digits[data[i] >> 4];
    out += digits[data[i] & 15];
  }
  return out;
}

// Writes a fresh Ed25519 key as PEM and returns its raw public key in hex.
std::string MakeKey(const std::filesystem::path& file, const char* passphrase = nullptr) {
  EVP_PKEY* key = nullptr;
  EVP_PKEY_CTX* context = EVP_PKEY_CTX_new_id(EVP_PKEY_ED25519, nullptr);
  EVP_PKEY_keygen_init(context);
  EVP_PKEY_keygen(context, &key);
  EVP_PKEY_CTX_free(context);
  FILE* out = std::fopen(file.string().c_str(), "wb");
  if (passphrase)
    PEM_write_PrivateKey(out, key, EVP_aes_256_cbc(), nullptr, 0, nullptr,
                         const_cast<char*>(passphrase));
  else
    PEM_write_PrivateKey(out, key, nullptr, nullptr, 0, nullptr, nullptr);
  std::fclose(out);
  std::array<uint8_t, 32> raw{};
  size_t size = raw.size();
  EVP_PKEY_get_raw_public_key(key, raw.data(), &size);
  EVP_PKEY_free(key);
  return Hex(raw.data(), raw.size());
}
}  // namespace

int main() {
  const auto dir = std::filesystem::temp_directory_path() / "bandesk_support_key_test";
  std::filesystem::create_directories(dir);
  const auto key_file = dir / "support-key.pem", other_file = dir / "other.pem";
  const auto public_key = MakeKey(key_file);
  MakeKey(other_file);
  const std::string host = "123456789";
  const std::string nonce(64, 'a'), other_nonce(64, 'b');

  Check(support_key::kPublicKey.size() == 64, "built-in public key is 32 bytes of hex");
  const auto signer = support_key::Signer::Load(key_file, {}, public_key);
  Check(signer != nullptr, "loads the matching private key");
  if (signer) {
    const auto signature = signer->Sign(host, nonce);
    Check(support_key::Verify(host, nonce, signature, public_key), "accepts a valid proof");
    Check(!support_key::Verify("987654321", nonce, signature, public_key),
          "rejects a proof made for another host");
    Check(!support_key::Verify(host, other_nonce, signature, public_key),
          "rejects a replayed proof (other nonce)");
    Check(!support_key::Verify(host, nonce, signature),
          "rejects a key other than the built-in one");
    auto broken = signature;
    broken[0] = broken[0] == '0' ? '1' : '0';
    Check(!support_key::Verify(host, nonce, broken, public_key), "rejects a changed signature");
  }
  Check(!support_key::Verify(host, nonce, "", public_key), "rejects an empty signature");
  Check(!support_key::Verify("", nonce, std::string(128, '0'), public_key), "rejects an empty host id");
  Check(!support_key::Signer::Load(other_file, {}, public_key), "refuses a key not matching the public key");
  Check(!support_key::Signer::Load(dir / "missing.pem", {}, public_key), "missing key file loads nothing");
  Check(!support_key::Signer::Encrypted(key_file), "a plain key is not encrypted");
  const auto locked_file = dir / "locked.pem";
  const auto locked_public = MakeKey(locked_file, "correct horse battery");
  Check(support_key::Signer::Encrypted(locked_file), "detects a passphrase-protected key");
  Check(!support_key::Signer::Load(locked_file, {}, locked_public),
        "a protected key does not load without its passphrase (and never prompts)");
  Check(!support_key::Signer::Load(locked_file, "wrong", locked_public), "rejects a wrong passphrase");
  const auto unlocked = support_key::Signer::Load(locked_file, "correct horse battery", locked_public);
  Check(unlocked != nullptr, "loads a protected key with its passphrase");
  if (unlocked)
    Check(support_key::Verify(host, nonce, unlocked->Sign(host, nonce), locked_public),
          "an unlocked key signs valid proofs");

  std::filesystem::remove_all(dir);
  if (failures) return 1;
  std::cout << "support_key_test: all passed\n";
  return 0;
}
