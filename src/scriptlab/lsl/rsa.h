/*
 * PinglyMotion Script Lab - RSA signatures for llSignRSA and llVerifyRSA
 *
 * RSASSA-PKCS1-v1_5 (RFC 8017, section 8.2) with SHA-1, SHA-224, SHA-256, SHA-384 or SHA-512, written from the RFC with a small
 * built-in big-number class (no outside library). Only for the sandbox's own tests and scripts: it is not constant-time and
 * must never guard anything real.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_RSA_H
#define LSL_RSA_H

#include <QByteArray>
#include <QString>

namespace lsl
{

class Rsa
{
  public:
    // the Base64 signature of the message, or an empty string when the key is not an RSA private key in PEM form (PKCS #8 or
    // PKCS #1), the algorithm is not one of the five (any case), or the key is too short for the digest
    static QString sign(const QString& privateKeyPem, const QByteArray& message, const QString& algorithm);
    // whether the Base64 signature is valid for the message under the public key (SPKI or PKCS #1 PEM) and the algorithm
    static bool verify(const QString& publicKeyPem, const QByteArray& message, const QString& signatureBase64, const QString& algorithm);
};

} // namespace lsl

#endif
