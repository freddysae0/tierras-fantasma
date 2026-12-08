// Self-signed TLS certificate for local development of the HTTPS authserver
// (docs/sistemas/23-protocolo-de-red.md R5). Made with Mbed TLS: EC P-256 key,
// SHA-256 signature, valid for "localhost" and 127.0.0.1.
//
// Never for production: a real deployment uses a certificate from a CA.
// Used by the tf_devcert tool (tools/dev-cert.ps1) and by the TLS test.
#pragma once

#include <filesystem>
#include <string>

namespace tf::net {

struct PemPair {
    std::string certificate;  // -----BEGIN CERTIFICATE-----
    std::string private_key;  // -----BEGIN EC PRIVATE KEY-----
};

// Throws std::runtime_error if Mbed TLS fails.
PemPair make_dev_certificate(int valid_days = 365);

// Writes both PEM files. False if a file cannot be written.
bool write_pem_pair(const PemPair& pair, const std::filesystem::path& cert_file, const std::filesystem::path& key_file);

}  // namespace tf::net
