#include "common/net/dev_cert.hpp"

#include "common/crypto.hpp"
#include "common/tls_init.hpp"

#include <mbedtls/ecp.h>
#include <mbedtls/pk.h>
#include <psa/crypto.h>
#include <mbedtls/x509_crt.h>

#include <array>
#include <chrono>
#include <ctime>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace tf::net {

namespace {

void check(int rc, const char* what) {
    if (rc != 0) throw std::runtime_error(std::string("dev certificate: ") + what + " failed (" + std::to_string(rc) + ")");
}

// "YYYYMMDDhhmmss" in UTC, the format Mbed TLS expects for the validity.
std::string x509_time(std::chrono::system_clock::time_point when) {
    const std::time_t t = std::chrono::system_clock::to_time_t(when);
    std::tm utc{};
#if defined(_WIN32)
    gmtime_s(&utc, &t);
#else
    gmtime_r(&t, &utc);
#endif
    char buffer[16] = {};
    std::strftime(buffer, sizeof(buffer), "%Y%m%d%H%M%S", &utc);
    return buffer;
}

// Random generator callback for Mbed TLS, backed by PSA (the OS entropy).
int psa_random(void*, unsigned char* output, std::size_t size) {
    return psa_generate_random(output, size) == PSA_SUCCESS ? 0 : -1;
}

// RAII for the Mbed TLS structures.
struct Pk {
    mbedtls_pk_context ctx;
    Pk() { mbedtls_pk_init(&ctx); }
    ~Pk() { mbedtls_pk_free(&ctx); }
};
struct CertWriter {
    mbedtls_x509write_cert ctx;
    CertWriter() { mbedtls_x509write_crt_init(&ctx); }
    ~CertWriter() { mbedtls_x509write_crt_free(&ctx); }
};

}  // namespace

PemPair make_dev_certificate(int valid_days) {
    crypto::init_mbedtls();

    Pk key;
    check(mbedtls_pk_setup(&key.ctx, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)), "pk_setup");
    check(mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(key.ctx), psa_random, nullptr),
          "ecp_gen_key");

    CertWriter crt;
    mbedtls_x509write_crt_set_version(&crt.ctx, MBEDTLS_X509_CRT_VERSION_3);
    mbedtls_x509write_crt_set_md_alg(&crt.ctx, MBEDTLS_MD_SHA256);
    mbedtls_x509write_crt_set_subject_key(&crt.ctx, &key.ctx);
    mbedtls_x509write_crt_set_issuer_key(&crt.ctx, &key.ctx);  // self-signed
    const char* name = "CN=localhost,O=Tierras Fantasma (desarrollo)";
    check(mbedtls_x509write_crt_set_subject_name(&crt.ctx, name), "subject_name");
    check(mbedtls_x509write_crt_set_issuer_name(&crt.ctx, name), "issuer_name");

    auto serial = crypto::random_bytes(16);
    serial[0] &= 0x7F;  // positive
    check(mbedtls_x509write_crt_set_serial_raw(&crt.ctx, serial.data(), serial.size()), "serial");

    const auto now = std::chrono::system_clock::now();
    const auto not_before = x509_time(now - std::chrono::hours(1));
    const auto not_after = x509_time(now + std::chrono::hours(24) * valid_days);
    check(mbedtls_x509write_crt_set_validity(&crt.ctx, not_before.c_str(), not_after.c_str()), "validity");
    check(mbedtls_x509write_crt_set_basic_constraints(&crt.ctx, 0, -1), "basic_constraints");

    // Subject alternative names: DNS localhost and IP 127.0.0.1.
    static constexpr std::string_view dns = "localhost";
    std::array<unsigned char, 4> ip{127, 0, 0, 1};
    mbedtls_x509_san_list ip_node{};
    ip_node.node.type = MBEDTLS_X509_SAN_IP_ADDRESS;
    ip_node.node.san.unstructured_name.p = ip.data();
    ip_node.node.san.unstructured_name.len = ip.size();
    mbedtls_x509_san_list dns_node{};
    dns_node.node.type = MBEDTLS_X509_SAN_DNS_NAME;
    dns_node.node.san.unstructured_name.p = reinterpret_cast<unsigned char*>(const_cast<char*>(dns.data()));
    dns_node.node.san.unstructured_name.len = dns.size();
    dns_node.next = &ip_node;
    check(mbedtls_x509write_crt_set_subject_alternative_name(&crt.ctx, &dns_node), "subject_alternative_name");

    std::vector<unsigned char> buffer(8192);
    PemPair pair;
    check(mbedtls_x509write_crt_pem(&crt.ctx, buffer.data(), buffer.size(), psa_random, nullptr),
          "write certificate");
    pair.certificate = reinterpret_cast<const char*>(buffer.data());
    std::fill(buffer.begin(), buffer.end(), 0);
    check(mbedtls_pk_write_key_pem(&key.ctx, buffer.data(), buffer.size()), "write key");
    pair.private_key = reinterpret_cast<const char*>(buffer.data());
    return pair;
}

bool write_pem_pair(const PemPair& pair, const std::filesystem::path& cert_file, const std::filesystem::path& key_file) {
    std::ofstream cert(cert_file, std::ios::binary | std::ios::trunc);
    std::ofstream key(key_file, std::ios::binary | std::ios::trunc);
    if (!cert || !key) return false;
    cert << pair.certificate;
    key << pair.private_key;
    return static_cast<bool>(cert) && static_cast<bool>(key);
}

}  // namespace tf::net
