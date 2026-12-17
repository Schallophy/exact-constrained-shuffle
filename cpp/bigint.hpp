// Minimal signed arbitrary-precision integer for the Exact Constrained Shuffle.
// Little-endian base 2^64 limbs, schoolbook multiplication, binary long division.
// No third-party dependencies.
#pragma once
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

struct BigInt {
    int sign = 0;               // -1, 0, +1
    std::vector<uint64_t> mag;  // little-endian, no trailing zero limbs; empty iff sign == 0

    BigInt() = default;
    BigInt(int64_t v) {
        if (v == 0) return;
        if (v < 0) {
            sign = -1;
            mag.push_back(uint64_t(-(v + 1)) + 1);
        } else {
            sign = 1;
            mag.push_back(uint64_t(v));
        }
    }
    static BigInt fromU64(uint64_t v) {
        BigInt r;
        if (v) { r.sign = 1; r.mag.push_back(v); }
        return r;
    }

    bool isZero() const { return sign == 0; }
    int signum() const { return sign; }

    void trimSelf() {
        while (!mag.empty() && mag.back() == 0) mag.pop_back();
        if (mag.empty()) sign = 0;
    }

    static void trim(std::vector<uint64_t>& v) {
        while (!v.empty() && v.back() == 0) v.pop_back();
    }

    size_t bitLen() const {
        if (mag.empty()) return 0;
        return (mag.size() - 1) * 64 + (64 - size_t(__builtin_clzll(mag.back())));
    }

    // ---- magnitude helpers ----
    static int cmpMag(const std::vector<uint64_t>& a, const std::vector<uint64_t>& b) {
        if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;
        for (size_t i = a.size(); i-- > 0;) {
            if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
        }
        return 0;
    }

    static std::vector<uint64_t> addMag(const std::vector<uint64_t>& a, const std::vector<uint64_t>& b) {
        size_t n = std::max(a.size(), b.size());
        std::vector<uint64_t> r;
        r.reserve(n + 1);
        unsigned __int128 carry = 0;
        for (size_t i = 0; i < n; ++i) {
            unsigned __int128 cur = carry + (i < a.size() ? a[i] : 0ULL) + (i < b.size() ? b[i] : 0ULL);
            r.push_back(uint64_t(cur));
            carry = cur >> 64;
        }
        if (carry) r.push_back(uint64_t(carry));
        return r;
    }

    // requires a >= b
    static std::vector<uint64_t> subMag(const std::vector<uint64_t>& a, const std::vector<uint64_t>& b) {
        std::vector<uint64_t> r;
        r.reserve(a.size());
        uint64_t borrow = 0;
        for (size_t i = 0; i < a.size(); ++i) {
            uint64_t av = a[i];
            uint64_t bv = i < b.size() ? b[i] : 0ULL;
            uint64_t t = av - bv;
            uint64_t b1 = av < bv;
            uint64_t u = t - borrow;
            uint64_t b2 = t < borrow;
            r.push_back(u);
            borrow = b1 | b2;
        }
        assert(borrow == 0);
        trim(r);
        return r;
    }

    static std::vector<uint64_t> mulMag(const std::vector<uint64_t>& a, const std::vector<uint64_t>& b) {
        if (a.empty() || b.empty()) return {};
        std::vector<uint64_t> r(a.size() + b.size(), 0);
        for (size_t i = 0; i < a.size(); ++i) {
            unsigned __int128 carry = 0;
            for (size_t j = 0; j < b.size(); ++j) {
                unsigned __int128 cur = (unsigned __int128)a[i] * b[j] + r[i + j] + carry;
                r[i + j] = uint64_t(cur);
                carry = cur >> 64;
            }
            size_t k = i + b.size();
            while (carry) {
                if (k == r.size()) r.push_back(0);
                unsigned __int128 cur = (unsigned __int128)r[k] + carry;
                r[k] = uint64_t(cur);
                carry = cur >> 64;
                ++k;
            }
        }
        trim(r);
        return r;
    }

    // ---- comparisons ----
    friend int cmp(const BigInt& a, const BigInt& b) {
        if (a.sign != b.sign) return a.sign < b.sign ? -1 : 1;
        if (a.sign == 0) return 0;
        int c = cmpMag(a.mag, b.mag);
        return a.sign > 0 ? c : -c;
    }
    bool operator<(const BigInt& o) const { return cmp(*this, o) < 0; }
    bool operator<=(const BigInt& o) const { return cmp(*this, o) <= 0; }
    bool operator>(const BigInt& o) const { return cmp(*this, o) > 0; }
    bool operator>=(const BigInt& o) const { return cmp(*this, o) >= 0; }
    bool operator==(const BigInt& o) const { return cmp(*this, o) == 0; }
    bool operator!=(const BigInt& o) const { return cmp(*this, o) != 0; }

    // ---- signed arithmetic ----
    friend BigInt operator-(const BigInt& a) {
        BigInt r = a;
        r.sign = -r.sign;
        return r;
    }
    friend BigInt operator+(const BigInt& a, const BigInt& b) {
        if (a.sign == 0) return b;
        if (b.sign == 0) return a;
        BigInt r;
        if (a.sign == b.sign) {
            r.sign = a.sign;
            r.mag = addMag(a.mag, b.mag);
        } else {
            int c = cmpMag(a.mag, b.mag);
            if (c == 0) return BigInt();
            if (c > 0) {
                r.sign = a.sign;
                r.mag = subMag(a.mag, b.mag);
            } else {
                r.sign = b.sign;
                r.mag = subMag(b.mag, a.mag);
            }
        }
        return r;
    }
    friend BigInt operator-(const BigInt& a, const BigInt& b) { return a + (-b); }
    friend BigInt operator*(const BigInt& a, const BigInt& b) {
        if (a.sign == 0 || b.sign == 0) return BigInt();
        BigInt r;
        r.sign = a.sign * b.sign;
        r.mag = mulMag(a.mag, b.mag);
        return r;
    }
    // in-place magnitude helpers (sign handled by callers)
    void addMagInPlace(const std::vector<uint64_t>& b) {
        if (mag.size() < b.size()) mag.resize(b.size(), 0);
        unsigned __int128 carry = 0;
        size_t i = 0;
        for (; i < b.size(); ++i) {
            unsigned __int128 cur = (unsigned __int128)mag[i] + b[i] + carry;
            mag[i] = uint64_t(cur);
            carry = cur >> 64;
        }
        while (carry) {
            if (i == mag.size()) { mag.push_back(uint64_t(carry)); carry = 0; }
            else {
                unsigned __int128 cur = (unsigned __int128)mag[i] + carry;
                mag[i] = uint64_t(cur);
                carry = cur >> 64;
                ++i;
            }
        }
    }
    // requires |this| >= b
    void subMagInPlace(const std::vector<uint64_t>& b) {
        uint64_t borrow = 0;
        for (size_t i = 0; i < mag.size(); ++i) {
            uint64_t av = mag[i];
            uint64_t bv = i < b.size() ? b[i] : 0ULL;
            uint64_t t = av - bv;
            uint64_t b1 = av < bv;
            uint64_t u = t - borrow;
            uint64_t b2 = t < borrow;
            mag[i] = u;
            borrow = b1 | b2;
        }
        assert(borrow == 0);
        trimSelf();
    }
    BigInt& operator+=(const BigInt& o) {
        if (o.sign == 0) return *this;
        if (sign == 0) { *this = o; return *this; }
        if (sign == o.sign) { addMagInPlace(o.mag); return *this; }
        int c = cmpMag(mag, o.mag);
        if (c == 0) { sign = 0; mag.clear(); }
        else if (c > 0) { subMagInPlace(o.mag); }
        else { std::vector<uint64_t> old = std::move(mag); mag = o.mag; subMagInPlace(old); sign = o.sign; }
        return *this;
    }
    BigInt& operator-=(const BigInt& o) {
        if (o.sign == 0) return *this;
        if (sign == 0) { sign = -o.sign; mag = o.mag; return *this; }
        if (sign != o.sign) { addMagInPlace(o.mag); return *this; }
        int c = cmpMag(mag, o.mag);
        if (c == 0) { sign = 0; mag.clear(); }
        else if (c > 0) { subMagInPlace(o.mag); }
        else { std::vector<uint64_t> old = std::move(mag); mag = o.mag; subMagInPlace(old); sign = -o.sign; }
        return *this;
    }
    BigInt& operator*=(const BigInt& o) { *this = *this * o; return *this; }

    // ---- small-multiplier helpers ----
    void mulSmallInPlace(uint64_t m) {
        if (sign == 0 || m == 1) return;
        if (m == 0) { sign = 0; mag.clear(); return; }
        unsigned __int128 carry = 0;
        for (auto& x : mag) {
            unsigned __int128 cur = (unsigned __int128)x * m + carry;
            x = uint64_t(cur);
            carry = cur >> 64;
        }
        while (carry) {
            mag.push_back(uint64_t(carry));
            carry >>= 64;
        }
    }
    // adds a nonnegative small value to a nonnegative number
    void addSmallInPlace(uint64_t v) {
        if (v == 0) return;
        if (sign == 0) { sign = 1; mag.push_back(v); return; }
        assert(sign > 0);
        unsigned __int128 carry = v;
        size_t i = 0;
        while (carry) {
            if (i == mag.size()) mag.push_back(0);
            unsigned __int128 cur = (unsigned __int128)mag[i] + carry;
            mag[i] = uint64_t(cur);
            carry = cur >> 64;
            ++i;
        }
    }
    // divides magnitude in place by small d, returns remainder
    static uint64_t divSmallInPlace(std::vector<uint64_t>& a, uint64_t d) {
        unsigned __int128 rem = 0;
        for (size_t i = a.size(); i-- > 0;) {
            unsigned __int128 cur = (rem << 64) | a[i];
            a[i] = uint64_t(cur / d);
            rem = cur % d;
        }
        trim(a);
        return uint64_t(rem);
    }

    // positive exact division by a small integer
    BigInt divExactSmall(uint64_t d) const {
        assert(sign >= 0 && d > 0);
        BigInt r = *this;
        uint64_t rem = divSmallInPlace(r.mag, d);
        if (rem != 0) throw std::logic_error("BigInt::divExactSmall: inexact");
        r.trimSelf();
        return r;
    }

    // ---- division of nonnegative numbers: a = b*q + r, 0 <= r < b ----
    // Knuth Algorithm D in base 2^32 (schoolbook long division).
    static void divmodPos(const BigInt& a, const BigInt& b, BigInt& q, BigInt& r) {
        assert(a.sign >= 0 && b.sign > 0);
        if (cmpMag(a.mag, b.mag) < 0) { q = BigInt(); r = a; return; }
        // convert magnitudes to base 2^32
        auto to32 = [](const std::vector<uint64_t>& m) {
            std::vector<uint32_t> v;
            v.reserve(m.size() * 2);
            for (uint64_t x : m) { v.push_back(uint32_t(x)); v.push_back(uint32_t(x >> 32)); }
            while (!v.empty() && v.back() == 0) v.pop_back();
            return v;
        };
        auto from32 = [](const std::vector<uint32_t>& v) {
            std::vector<uint64_t> m;
            m.reserve((v.size() + 1) / 2);
            for (size_t i = 0; i < v.size(); i += 2) {
                uint64_t lo = v[i];
                uint64_t hi = i + 1 < v.size() ? v[i + 1] : 0;
                m.push_back(lo | (hi << 32));
            }
            trim(m);
            return m;
        };
        std::vector<uint32_t> u = to32(a.mag), v = to32(b.mag);
        const size_t n = v.size();
        const size_t m = u.size() - n;
        u.resize(m + n + 1, 0);
        const unsigned s = (unsigned)__builtin_clz(v[n - 1]);
        if (s) {
            uint32_t carry = 0;
            for (size_t i = 0; i < n; ++i) {
                uint32_t nc = v[i] >> (32 - s);
                v[i] = (v[i] << s) | carry;
                carry = nc;
            }
            carry = 0;
            for (size_t i = 0; i < m + n + 1; ++i) {
                uint32_t nc = u[i] >> (32 - s);
                u[i] = (u[i] << s) | carry;
                carry = nc;
            }
        }
        std::vector<uint32_t> qd(m + 1, 0);
        const uint64_t B32 = 1ULL << 32;
        const uint32_t vtop1 = v[n - 1];
        const uint32_t vtop2 = n >= 2 ? v[n - 2] : 0;
        for (size_t jj = m + 1; jj-- > 0;) {
            const size_t j = jj;
            uint64_t num = (uint64_t(u[j + n]) << 32) | u[j + n - 1];
            uint64_t qhat = num / vtop1;
            uint64_t rhat = num % vtop1;
            if (qhat >= B32) {
                qhat = B32 - 1;
                rhat = num - qhat * vtop1;
            }
            while (rhat < B32 && n >= 2 && qhat * vtop2 > (rhat << 32) + u[j + n - 2]) {
                qhat--;
                rhat += vtop1;
            }
            // u[j .. j+n] -= qhat * v[0 .. n-1]
            uint64_t carry = 0, borrow = 0;
            for (size_t i = 0; i < n; ++i) {
                uint64_t p = qhat * v[i] + carry;
                carry = p >> 32;
                uint64_t t = uint64_t(u[j + i]) - uint32_t(p) - borrow;
                u[j + i] = uint32_t(t);
                borrow = t >> 63;
            }
            uint64_t t = uint64_t(u[j + n]) - carry - borrow;
            u[j + n] = uint32_t(t);
            bool negative = (t >> 63) != 0;
            if (negative) {
                qhat--;
                uint64_t c = 0;
                for (size_t i = 0; i < n; ++i) {
                    uint64_t sum = uint64_t(u[j + i]) + v[i] + c;
                    u[j + i] = uint32_t(sum);
                    c = sum >> 32;
                }
                u[j + n] = uint32_t(uint64_t(u[j + n]) + c);
            }
            qd[j] = uint32_t(qhat);
        }
        // remainder = u[0..n) >> s
        std::vector<uint32_t> remd(n, 0);
        if (s == 0) {
            for (size_t i = 0; i < n; ++i) remd[i] = u[i];
        } else {
            for (size_t i = 0; i < n; ++i) {
                uint32_t hi = i + 1 < n ? u[i + 1] : 0;
                remd[i] = (u[i] >> s) | (hi << (32 - s));
            }
        }
        q.mag = from32(qd);
        q.sign = q.mag.empty() ? 0 : 1;
        r.mag = from32(remd);
        r.sign = r.mag.empty() ? 0 : 1;
    }

    // (reference bit-at-a-time implementation, kept for tests)
    static void divmodPosBinary(const BigInt& a, const BigInt& b, BigInt& q, BigInt& r) {
        assert(a.sign >= 0 && b.sign > 0);
        if (cmpMag(a.mag, b.mag) < 0) {
            q = BigInt();
            r = a;
            return;
        }
        const size_t nb = a.bitLen();
        std::vector<uint64_t> qm((nb + 63) / 64, 0);
        const size_t bl = b.mag.size();
        std::vector<uint64_t> rem(bl + 1, 0);
        size_t rlen = 0;
        for (size_t i = nb; i-- > 0;) {
            uint64_t c = (a.mag[i >> 6] >> (i & 63)) & 1ULL;
            for (size_t k = 0; k < rlen; ++k) {
                uint64_t nc = rem[k] >> 63;
                rem[k] = (rem[k] << 1) | c;
                c = nc;
            }
            if (c) rem[rlen++] = c;
            bool ge;
            if (rlen != bl) ge = rlen > bl;
            else {
                ge = true;
                for (size_t k = bl; k-- > 0;) {
                    if (rem[k] != b.mag[k]) { ge = rem[k] > b.mag[k]; break; }
                }
            }
            if (ge) {
                uint64_t borrow = 0;
                for (size_t k = 0; k < bl; ++k) {
                    uint64_t av = rem[k];
                    uint64_t bv = b.mag[k];
                    uint64_t t = av - bv;
                    uint64_t b1 = av < bv;
                    uint64_t u = t - borrow;
                    uint64_t b2 = t < borrow;
                    rem[k] = u;
                    borrow = b1 | b2;
                }
                if (rlen == bl + 1) {
                    assert(rem[bl] == 1 && borrow == 1);
                    rem[bl] = 0;
                } else {
                    assert(borrow == 0);
                }
                while (rlen > 0 && rem[rlen - 1] == 0) --rlen;
                qm[i >> 6] |= 1ULL << (i & 63);
            }
        }
        trim(qm);
        q.sign = qm.empty() ? 0 : 1;
        q.mag = std::move(qm);
        rem.resize(rlen);
        r.sign = rem.empty() ? 0 : 1;
        r.mag = std::move(rem);
    }

    // a / b for nonnegative a and positive b; throws if the remainder is nonzero
    static BigInt divExact(const BigInt& a, const BigInt& b) {
        BigInt q, r;
        divmodPos(a, b, q, r);
        if (!r.isZero()) throw std::logic_error("BigInt::divExact: inexact division");
        return q;
    }

    // ---- decimal conversion ----
    std::string toString() const {
        if (sign == 0) return "0";
        std::vector<uint64_t> a = mag;
        std::vector<uint32_t> chunks;
        while (!a.empty()) {
            chunks.push_back(uint32_t(divSmallInPlace(a, 1000000000ULL)));
        }
        std::string s;
        if (sign < 0) s.push_back('-');
        s += std::to_string(chunks.back());
        for (size_t i = chunks.size() - 1; i-- > 0;) {
            std::string c = std::to_string(chunks[i]);
            s.append(9 - c.size(), '0');
            s += c;
        }
        return s;
    }

    static BigInt fromString(const std::string& str) {
        size_t i = 0;
        int sg = 1;
        if (i < str.size() && (str[i] == '+' || str[i] == '-')) {
            if (str[i] == '-') sg = -1;
            ++i;
        }
        if (i >= str.size()) throw std::invalid_argument("BigInt::fromString: empty");
        BigInt r;
        while (i < str.size()) {
            size_t take = std::min<size_t>(9, str.size() - i);
            uint64_t chunk = 0, mul = 1;
            for (size_t k = 0; k < take; ++k) {
                char ch = str[i + k];
                if (ch < '0' || ch > '9') throw std::invalid_argument("BigInt::fromString: bad digit");
                chunk = chunk * 10 + uint64_t(ch - '0');
                mul *= 10;
            }
            r.mulSmallInPlace(mul);
            r.addSmallInPlace(chunk);
            i += take;
        }
        if (!r.mag.empty()) r.sign = sg;
        return r;
    }
};

// Adds (or subtracts) a magnitude to acc with sign ps, reusing storage.
inline void addMagSigned(BigInt& acc, std::vector<uint64_t>& prod, int ps) {
    if (prod.empty()) return;
    if (acc.sign == 0) {
        acc.sign = ps;
        acc.mag = prod;
        return;
    }
    if (acc.sign == ps) {
        acc.addMagInPlace(prod);
        return;
    }
    int c = BigInt::cmpMag(acc.mag, prod);
    if (c == 0) {
        acc.sign = 0;
        acc.mag.clear();
    } else if (c > 0) {
        acc.subMagInPlace(prod);
    } else {
        std::vector<uint64_t> old = std::move(acc.mag);
        acc.mag = prod;
        acc.subMagInPlace(old);
        acc.sign = ps;
    }
}

// acc += (negate ? -1 : +1) * a * b, without allocating a temporary BigInt each call.
inline void addMulS(BigInt& acc, const BigInt& a, const BigInt& b, bool negate = false) {
    if (a.sign == 0 || b.sign == 0) return;
    thread_local std::vector<uint64_t> prod;
    int ps = a.sign * b.sign;
    if (negate) ps = -ps;
    const BigInt* x = &a;
    const BigInt* y = &b;
    if (x->mag.size() > 1 && y->mag.size() == 1) std::swap(x, y);
    if (x->mag.size() == 1) {
        // single-limb × multi-limb fast path
        const uint64_t f = x->mag[0];
        const size_t q = y->mag.size();
        prod.resize(q + 1);
        unsigned __int128 carry = 0;
        for (size_t j = 0; j < q; ++j) {
            unsigned __int128 cur = (unsigned __int128)f * y->mag[j] + carry;
            prod[j] = uint64_t(cur);
            carry = cur >> 64;
        }
        prod[q] = uint64_t(carry);
        BigInt::trim(prod);
        addMagSigned(acc, prod, ps);
        return;
    }
    const size_t p = a.mag.size(), q = b.mag.size();
    prod.assign(p + q, 0);
    for (size_t i = 0; i < p; ++i) {
        unsigned __int128 carry = 0;
        for (size_t j = 0; j < q; ++j) {
            unsigned __int128 cur = (unsigned __int128)a.mag[i] * b.mag[j] + prod[i + j] + carry;
            prod[i + j] = uint64_t(cur);
            carry = cur >> 64;
        }
        size_t k = i + q;
        while (carry) {
            if (k == prod.size()) prod.push_back(0);
            unsigned __int128 cur = (unsigned __int128)prod[k] + carry;
            prod[k] = uint64_t(cur);
            carry = cur >> 64;
            ++k;
        }
    }
    BigInt::trim(prod);
    addMagSigned(acc, prod, ps);
}
