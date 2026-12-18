#include "support_key.h"

#include <openssl/evp.h>
#include <openssl/pem.h>

#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>


namespace crossdesk::support_key {
namespace {

bool IsHex(std::string_view value, size_t bytes) {
  if (value.size() != bytes * 2) return false;
  for (const char c : value)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  return true;
}

std::string Hex(const uint8_t* data, size_t size) {
  static constexpr char digits[] = "0123456789abcdef";
  std::string out;
  out.reserve(size * 2);
  for (size_t i = 0; i < size; ++i) {
    out += digits[data[i] >> 4];
    out += digits[data[i] & 15];
  }
  return out;
}

// Supplies the passphrase. With none, decryption fails at once instead of
// OpenSSL asking on a console that a desktop app does not have.
int PassphraseCallback(char* buffer, int size, int, void* data) {
  const auto* passphrase = static_cast<const std::string_view*>(data);
  if (!passphrase || passphrase->empty() || passphrase->size() > static_cast<size_t>(size)) return 0;
  std::memcpy(buffer, passphrase->data(), passphrase->size());
  return static_cast<int>(passphrase->size());
}

}  // namespace

struct Signer::Key {
  std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> pkey{nullptr, EVP_PKEY_free};
};

std::string Transcript(std::string_view host_id, std::string_view nonce) {
  std::string text = "bandesk-attest-v1\n";
  text += host_id;
  text += '\n';
  text += nonce;
  return text;
}

bool Verify(std::string_view host_id, std::string_view nonce,
            const std::string& signature, std::string_view public_key) {
  if (host_id.empty() || host_id.size() > 64 || !IsHex(nonce, 32) ||
      !IsHex(public_key, 32) || !IsHex(signature, 64)) return false;
  std::array<uint8_t, 32> raw{};
  std::array<uint8_t, 64> sig{};
  for (size_t i = 0; i < raw.size(); ++i)
    raw[i] = static_cast<uint8_t>(std::stoi(std::string(public_key.substr(i * 2, 2)), nullptr, 16));
  for (size_t i = 0; i < sig.size(); ++i)
    sig[i] = static_cast<uint8_t>(std::stoi(signature.substr(i * 2, 2), nullptr, 16));
  std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(
      EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, raw.data(), raw.size()), EVP_PKEY_free);
  std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(), EVP_MD_CTX_free);
  const auto text = Transcript(host_id, nonce);
  return key && context &&
         EVP_DigestVerifyInit(context.get(), nullptr, nullptr, nullptr, key.get()) == 1 &&
         EVP_DigestVerify(context.get(), sig.data(), sig.size(),
                          reinterpret_cast<const uint8_t*>(text.data()), text.size()) == 1;
}

Signer::Signer(std::unique_ptr<Key> key) : key_(std::move(key)) {}
Signer::~Signer() = default;

bool Signer::Encrypted(const std::filesystem::path& file) {
  std::error_code error;
  if (!std::filesystem::is_regular_file(file, error) ||
      std::filesystem::file_size(file, error) > 4096) return false;
  std::ifstream in(file, std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  return text.find("ENCRYPTED") != std::string::npos;
}

std::unique_ptr<Signer> Signer::Load(const std::filesystem::path& file,
                                     std::string_view passphrase,
                                     std::string_view public_key) {
  std::error_code error;
  if (!std::filesystem::is_regular_file(file, error) ||
      std::filesystem::file_size(file, error) > 4096) return nullptr;
#ifdef _WIN32
  FILE* handle = _wfopen(file.c_str(), L"rb");
#else
  FILE* handle = std::fopen(file.c_str(), "rb");
#endif
  if (!handle) return nullptr;
  auto key = std::make_unique<Key>();
  key->pkey.reset(PEM_read_PrivateKey(handle, nullptr, PassphraseCallback, &passphrase));
  std::fclose(handle);
  if (!key->pkey || EVP_PKEY_get_id(key->pkey.get()) != EVP_PKEY_ED25519) return nullptr;
  std::array<uint8_t, 32> raw{};
  size_t size = raw.size();
  if (EVP_PKEY_get_raw_public_key(key->pkey.get(), raw.data(), &size) != 1 || size != 32 ||
      Hex(raw.data(), raw.size()) != public_key) return nullptr;
  return std::unique_ptr<Signer>(new Signer(std::move(key)));
}

std::string Signer::Sign(std::string_view host_id, std::string_view nonce) const {
  const auto text = Transcript(host_id, nonce);
  std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(), EVP_MD_CTX_free);
  std::array<uint8_t, 64> signature{};
  size_t size = signature.size();
  if (!context ||
      EVP_DigestSignInit(context.get(), nullptr, nullptr, nullptr, key_->pkey.get()) != 1 ||
      EVP_DigestSign(context.get(), signature.data(), &size,
                     reinterpret_cast<const uint8_t*>(text.data()), text.size()) != 1 ||
      size != 64) return {};
  return Hex(signature.data(), signature.size());
}

}  // namespace crossdesk::support_key
