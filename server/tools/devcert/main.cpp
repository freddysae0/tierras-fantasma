// tf_devcert: writes a self-signed TLS certificate for the local authserver
// (docs/sistemas/23-protocolo-de-red.md R5). Usually run through tools/dev-cert.ps1.
//
//   tf_devcert <cert.pem> <key.pem> [days]
#include "common/net/dev_cert.hpp"

#include <exception>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Uso: tf_devcert <certificado.pem> <clave.pem> [dias]\n";
        return 2;
    }
    try {
        const int days = argc > 3 ? std::stoi(argv[3]) : 365;
        const auto pair = tf::net::make_dev_certificate(days);
        if (!tf::net::write_pem_pair(pair, argv[1], argv[2])) {
            std::cerr << "No se pudieron escribir los archivos.\n";
            return 1;
        }
        std::cout << "Certificado de desarrollo (localhost, 127.0.0.1, " << days << " dias):\n"
                  << "  " << argv[1] << "\n  " << argv[2] << "\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
