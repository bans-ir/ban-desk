#ifndef _SUPPORT_KEY_H_
#define _SUPPORT_KEY_H_

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace crossdesk::support_key {

// Ed25519 public key of BanDesk support (raw, hex). A controller that proves
// it holds the matching private key joins without a password or approval.
inline constexpr std::string_view kPublicKey =
    "6b5c1b94a7e9712e8487e2b31e13aab717c6ddfe6332e57db6d23b06251e7cec";

// The signed text binds the proof to one host and one fresh host nonce, so a
// proof can neither be replayed nor relayed to a different host.
std::string Transcript(std::string_view host_id, std::string_view nonce);

bool Verify(std::string_view host_id, std::string_view nonce,
            const std::string& signature, std::string_view public_key = kPublicKey);

class Signer {
 public:
  // Reads an Ed25519 private key in PEM form, encrypted with `passphrase`
  // or not encrypted. Returns null when the file is missing, unreadable,
  // the passphrase is wrong, or the key does not match `public_key`.
  static std::unique_ptr<Signer> Load(const std::filesystem::path& file,
                                      std::string_view passphrase = {},
                                      std::string_view public_key = kPublicKey);
  // True for a passphrase-protected key file.
  static bool Encrypted(const std::filesystem::path& file);
  ~Signer();
  std::string Sign(std::string_view host_id, std::string_view nonce) const;

 private:
  struct Key;
  explicit Signer(std::unique_ptr<Key> key);
  std::unique_ptr<Key> key_;
};

}  // namespace crossdesk::support_key

#endif
