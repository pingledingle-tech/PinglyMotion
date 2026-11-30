/*
 * PinglyMotion Script Lab - RSA signatures for llSignRSA and llVerifyRSA (see rsa.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "rsa.h"

#include <algorithm>
#include <cstdint>
#include <vector>

#include <QCryptographicHash>
#include <QStringList>

namespace lsl
{

namespace
{

// ---------------------------------------------------------------- unsigned big numbers, 32-bit limbs, least significant first

struct Big
{
  std::vector<uint32_t> d;

  void trim() { while (!d.empty() && d.back() == 0) d.pop_back(); }
  bool isZero() const { return d.empty(); }
  int bits() const
  {
    if (d.empty()) return 0;
    int b = int(d.size() - 1) * 32;
    for (uint32_t t = d.back(); t; t >>= 1) ++b;
    return b;
  }
  static Big fromBytes(const QByteArray& bytes)
  {
    Big r;
    for (int i = bytes.size() - 1, k = 0; i >= 0; --i, ++k)
    {
      if (k % 4 == 0) r.d.push_back(0);
      r.d.back() |= uint32_t(uint8_t(bytes[i])) << (8 * (k % 4));
    }
    r.trim();
    return r;
  }
  // big-endian, exactly len bytes; empty when the number does not fit
  QByteArray toBytes(int len) const
  {
    QByteArray out(len, '\0');
    for (size_t i = 0; i < d.size(); ++i)
      for (int k = 0; k < 4; ++k)
      {
        const int at = len - 1 - int(i * 4) - k;
        const uint8_t byte = uint8_t(d[i] >> (8 * k));
        if (at < 0) { if (byte) return QByteArray(); }
        else out[at] = char(byte);
      }
    return out;
  }
  static Big fromUint(uint32_t v) { Big r; if (v) r.d.push_back(v); return r; }
};

int cmp(const Big& a, const Big& b)
{
  if (a.d.size() != b.d.size()) return a.d.size() < b.d.size() ? -1 : 1;
  for (size_t i = a.d.size(); i-- > 0;)
    if (a.d[i] != b.d[i]) return a.d[i] < b.d[i] ? -1 : 1;
  return 0;
}

Big add(const Big& a, const Big& b)
{
  Big r;
  uint64_t carry = 0;
  for (size_t i = 0; i < std::max(a.d.size(), b.d.size()) || carry; ++i)
  {
    const uint64_t s = carry + (i < a.d.size() ? a.d[i] : 0) + (i < b.d.size() ? b.d[i] : 0);
    r.d.push_back(uint32_t(s));
    carry = s >> 32;
  }
  r.trim();
  return r;
}

// a - b, for a >= b
Big sub(const Big& a, const Big& b)
{
  Big r;
  int64_t borrow = 0;
  for (size_t i = 0; i < a.d.size(); ++i)
  {
    int64_t t = int64_t(a.d[i]) - borrow - (i < b.d.size() ? int64_t(b.d[i]) : 0);
    borrow = t < 0 ? 1 : 0;
    if (t < 0) t += (int64_t(1) << 32);
    r.d.push_back(uint32_t(t));
  }
  r.trim();
  return r;
}

Big mul(const Big& a, const Big& b)
{
  Big r;
  if (a.isZero() || b.isZero()) return r;
  r.d.assign(a.d.size() + b.d.size(), 0);
  for (size_t i = 0; i < a.d.size(); ++i)
  {
    uint64_t carry = 0;
    for (size_t j = 0; j < b.d.size(); ++j)
    {
      const uint64_t t = uint64_t(a.d[i]) * b.d[j] + r.d[i + j] + carry;
      r.d[i + j] = uint32_t(t);
      carry = t >> 32;
    }
    r.d[i + b.d.size()] = uint32_t(carry);
  }
  r.trim();
  return r;
}

// u / v with remainder (Knuth, The Art of Computer Programming 4.3.1, algorithm D); v must not be zero
void divmod(const Big& u, const Big& v, Big& q, Big& r)
{
  q = Big();
  if (cmp(u, v) < 0) { r = u; return; }
  const size_t n = v.d.size(), m = u.d.size() - n;
  if (n == 1)
  {
    q.d.assign(u.d.size(), 0);
    uint64_t rem = 0;
    for (size_t i = u.d.size(); i-- > 0;)
    {
      const uint64_t cur = (rem << 32) | u.d[i];
      q.d[i] = uint32_t(cur / v.d[0]);
      rem = cur % v.d[0];
    }
    q.trim();
    r = Big::fromUint(uint32_t(rem));
    return;
  }
  int s = 0;
  while (!((v.d[n - 1] << s) & 0x80000000u)) ++s;
  std::vector<uint32_t> vn(n), un(u.d.size() + 1);
  for (size_t i = n - 1; i > 0; --i) vn[i] = (v.d[i] << s) | (s ? uint32_t(uint64_t(v.d[i - 1]) >> (32 - s)) : 0);
  vn[0] = v.d[0] << s;
  un[u.d.size()] = s ? uint32_t(uint64_t(u.d[u.d.size() - 1]) >> (32 - s)) : 0;
  for (size_t i = u.d.size() - 1; i > 0; --i) un[i] = (u.d[i] << s) | (s ? uint32_t(uint64_t(u.d[i - 1]) >> (32 - s)) : 0);
  un[0] = u.d[0] << s;
  q.d.assign(m + 1, 0);
  const uint64_t B = uint64_t(1) << 32;
  for (size_t j = m + 1; j-- > 0;)
  {
    const uint64_t num = (uint64_t(un[j + n]) << 32) | un[j + n - 1];
    uint64_t qhat = num / vn[n - 1], rhat = num % vn[n - 1];
    while (qhat >= B || qhat * vn[n - 2] > ((rhat << 32) | un[j + n - 2]))
    {
      --qhat;
      rhat += vn[n - 1];
      if (rhat >= B) break;
    }
    int64_t borrow = 0;
    uint64_t carry = 0;
    for (size_t i = 0; i < n; ++i)
    {
      const uint64_t p = qhat * vn[i] + carry;
      carry = p >> 32;
      const int64_t t = int64_t(un[i + j]) - borrow - int64_t(p & 0xFFFFFFFFu);
      un[i + j] = uint32_t(t);
      borrow = t < 0 ? 1 : 0;
    }
    const int64_t t = int64_t(un[j + n]) - borrow - int64_t(carry);
    un[j + n] = uint32_t(t);
    if (t < 0)
    {
      --qhat;
      uint64_t c = 0;
      for (size_t i = 0; i < n; ++i)
      {
        const uint64_t sum = uint64_t(un[i + j]) + vn[i] + c;
        un[i + j] = uint32_t(sum);
        c = sum >> 32;
      }
      un[j + n] += uint32_t(c);
    }
    q.d[j] = uint32_t(qhat);
  }
  q.trim();
  r.d.assign(n, 0);
  for (size_t i = 0; i < n; ++i) r.d[i] = (un[i] >> s) | (s ? uint32_t(uint64_t(un[i + 1]) << (32 - s)) : 0);
  r.trim();
}

Big mod(const Big& a, const Big& m)
{
  Big q, r;
  divmod(a, m, q, r);
  return r;
}

Big mulmod(const Big& a, const Big& b, const Big& m) { return mod(mul(a, b), m); }

// base^exp mod m, left to right
Big powmod(const Big& base, const Big& exp, const Big& m)
{
  Big result = Big::fromUint(1);
  const Big b = mod(base, m);
  for (int i = exp.bits() - 1; i >= 0; --i)
  {
    result = mulmod(result, result, m);
    if ((exp.d[size_t(i) / 32] >> (i % 32)) & 1) result = mulmod(result, b, m);
  }
  return mod(result, m);
}

// ---------------------------------------------------------------- DER and PEM

struct Der
{
  const uint8_t* p;
  const uint8_t* end;
  // reads one element with this tag; false when the tag differs or the data is cut
  bool read(uint8_t tag, Der& inner)
  {
    if (p >= end || *p != tag) return false;
    ++p;
    if (p >= end) return false;
    size_t len = *p++;
    if (len & 0x80)
    {
      const int bytes = int(len & 0x7F);
      if (bytes == 0 || bytes > 4 || end - p < bytes) return false;
      len = 0;
      for (int i = 0; i < bytes; ++i) len = (len << 8) | *p++;
    }
    if (size_t(end - p) < len) return false;
    inner = Der{p, p + len};
    p += len;
    return true;
  }
  bool integer(Big& out)
  {
    Der in;
    if (!read(0x02, in)) return false;
    out = Big::fromBytes(QByteArray(reinterpret_cast<const char*>(in.p), int(in.end - in.p)));
    return true;
  }
  bool atEnd() const { return p == end; }
};

const uint8_t RSA_OID[] = {0x06, 0x09, 0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01, 0x01};

// the body of the first PEM block whose label is one of the labels, decoded; empty when there is none
QByteArray pemBody(const QString& text, const QStringList& labels, QString* label = nullptr)
{
  const QString begin = "-----BEGIN ";
  int at = text.indexOf(begin);
  if (at < 0) return QByteArray();
  const int nameStart = at + begin.size();
  const int nameEnd = text.indexOf("-----", nameStart);
  if (nameEnd < 0) return QByteArray();
  const QString name = text.mid(nameStart, nameEnd - nameStart);
  if (!labels.contains(name)) return QByteArray();
  const int bodyStart = nameEnd + 5;
  const int end = text.indexOf("-----END " + name + "-----", bodyStart);
  if (end < 0) return QByteArray();
  QString body = text.mid(bodyStart, end - bodyStart);
  QString clean;
  for (QChar c : body) if (!c.isSpace()) clean += c;
  if (label) *label = name;
  const QByteArray raw = QByteArray::fromBase64(clean.toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
  return raw;
}

struct PrivateKey { Big n, e, d, p, q, dp, dq, qinv; };
struct PublicKey { Big n, e; };

bool parsePkcs1Private(Der der, PrivateKey& k)
{
  Der seq;
  if (!der.read(0x30, seq)) return false;
  Big version;
  if (!seq.integer(version) || !version.isZero()) return false;
  return seq.integer(k.n) && seq.integer(k.e) && seq.integer(k.d) && seq.integer(k.p) && seq.integer(k.q) && seq.integer(k.dp) &&
         seq.integer(k.dq) && seq.integer(k.qinv) && !k.n.isZero() && !k.d.isZero();
}

bool parsePrivate(const QString& pem, PrivateKey& k)
{
  QString label;
  const QByteArray der = pemBody(pem, {"PRIVATE KEY", "RSA PRIVATE KEY"}, &label);
  if (der.isEmpty()) return false;
  Der top{reinterpret_cast<const uint8_t*>(der.constData()), reinterpret_cast<const uint8_t*>(der.constData()) + der.size()};
  if (label == "RSA PRIVATE KEY") return parsePkcs1Private(top, k);
  // PKCS #8: version, algorithm (must be rsaEncryption), the key as an octet string
  Der seq, alg, octets;
  Big version;
  if (!top.read(0x30, seq) || !seq.integer(version) || !seq.read(0x30, alg) || !seq.read(0x04, octets)) return false;
  if (size_t(alg.end - alg.p) < sizeof(RSA_OID) || !std::equal(RSA_OID, RSA_OID + sizeof(RSA_OID), alg.p)) return false;
  return parsePkcs1Private(octets, k);
}

bool parsePublic(const QString& pem, PublicKey& k)
{
  QString label;
  const QByteArray der = pemBody(pem, {"PUBLIC KEY", "RSA PUBLIC KEY"}, &label);
  if (der.isEmpty()) return false;
  Der top{reinterpret_cast<const uint8_t*>(der.constData()), reinterpret_cast<const uint8_t*>(der.constData()) + der.size()};
  Der seq;
  if (!top.read(0x30, seq)) return false;
  if (label == "PUBLIC KEY")
  {
    Der alg, bits;
    if (!seq.read(0x30, alg) || !seq.read(0x03, bits)) return false;
    if (size_t(alg.end - alg.p) < sizeof(RSA_OID) || !std::equal(RSA_OID, RSA_OID + sizeof(RSA_OID), alg.p)) return false;
    if (bits.p >= bits.end || *bits.p != 0) return false;
    ++bits.p;
    Der inner, rsaSeq;
    inner = bits;
    if (!inner.read(0x30, rsaSeq)) return false;
    return rsaSeq.integer(k.n) && rsaSeq.integer(k.e) && !k.n.isZero();
  }
  return seq.integer(k.n) && seq.integer(k.e) && !k.n.isZero();
}

// ---------------------------------------------------------------- PKCS #1 v1.5 padding

struct Algo { QCryptographicHash::Algorithm hash; const char* prefixHex; };

bool algorithm(const QString& given, Algo& out)
{
  const QString name = given.toLower();   // rezless measured that "SHA1" verifies; a dash, a space or another name does not
  // the DigestInfo prefixes of RFC 8017, section 9.2, note 1
  if (name == "sha1") out = {QCryptographicHash::Sha1, "3021300906052b0e03021a05000414"};
  else if (name == "sha224") out = {QCryptographicHash::Sha224, "302d300d06096086480165030402040500041c"};
  else if (name == "sha256") out = {QCryptographicHash::Sha256, "3031300d060960864801650304020105000420"};
  else if (name == "sha384") out = {QCryptographicHash::Sha384, "3041300d060960864801650304020205000430"};
  else if (name == "sha512") out = {QCryptographicHash::Sha512, "3051300d060960864801650304020305000440"};
  else return false;
  return true;
}

// 0x00 0x01 FF..FF 0x00 DigestInfo, k bytes long; empty when the key is too short
QByteArray encode(const QByteArray& message, const Algo& algo, int k)
{
  const QByteArray t = QByteArray::fromHex(algo.prefixHex) + QCryptographicHash::hash(message, algo.hash);
  if (k < t.size() + 11) return QByteArray();
  QByteArray em;
  em.append(char(0x00)).append(char(0x01)).append(QByteArray(k - t.size() - 3, char(0xFF))).append(char(0x00)).append(t);
  return em;
}

} // namespace

QString Rsa::sign(const QString& privateKeyPem, const QByteArray& message, const QString& algorithmName)
{
  Algo algo;
  PrivateKey key;
  if (!algorithm(algorithmName, algo) || !parsePrivate(privateKeyPem, key)) return QString();
  const int k = (key.n.bits() + 7) / 8;
  const QByteArray em = encode(message, algo, k);
  if (em.isEmpty()) return QString();
  const Big m = Big::fromBytes(em);
  if (cmp(m, key.n) >= 0) return QString();
  Big s;
  if (!key.p.isZero() && !key.q.isZero())
  {
    // with the Chinese remainder theorem: two half-size powers
    const Big m1 = powmod(mod(m, key.p), key.dp, key.p), m2 = powmod(mod(m, key.q), key.dq, key.q);
    const Big m2p = mod(m2, key.p);
    const Big diff = cmp(m1, m2p) >= 0 ? sub(m1, m2p) : sub(add(m1, key.p), m2p);
    const Big h = mulmod(key.qinv, diff, key.p);
    s = add(m2, mul(h, key.q));
  }
  else s = powmod(m, key.d, key.n);
  const QByteArray out = s.toBytes(k);
  if (out.isEmpty()) return QString();
  // a check with the public exponent catches a damaged key
  if (cmp(powmod(s, key.e, key.n), m) != 0) return QString();
  return QString::fromLatin1(out.toBase64());
}

bool Rsa::verify(const QString& publicKeyPem, const QByteArray& message, const QString& signatureBase64, const QString& algorithmName)
{
  Algo algo;
  PublicKey key;
  if (!algorithm(algorithmName, algo) || !parsePublic(publicKeyPem, key)) return false;
  const QByteArray sig = QByteArray::fromBase64(signatureBase64.toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
  const int k = (key.n.bits() + 7) / 8;
  if (sig.size() != k) return false;
  const Big s = Big::fromBytes(sig);
  if (cmp(s, key.n) >= 0) return false;
  const QByteArray em = encode(message, algo, k);
  if (em.isEmpty()) return false;
  return powmod(s, key.e, key.n).toBytes(k) == em;
}

} // namespace lsl
