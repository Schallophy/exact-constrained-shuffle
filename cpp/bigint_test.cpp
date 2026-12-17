#include "bigint.hpp"
#include <cstdio>
#include <random>

static void checkDivVsBinary(const BigInt& a, const BigInt& b) {
    BigInt q1, r1, q2, r2;
    BigInt::divmodPos(a, b, q1, r1);
    BigInt::divmodPosBinary(a, b, q2, r2);
    if (!(q1 == q2) || !(r1 == r2) || !(q1 * b + r1 == a) || r1 >= b || r1.signum() < 0) {
        std::printf("knuth vs binary FAIL\n");
        std::exit(1);
    }
}

int main() {
    std::mt19937_64 rng(12345);
    // stress Knuth division against the bit-at-a-time reference, including edge shapes
    for (int it = 0; it < 20000; ++it) {
        auto mk = [&](int limbs) {
            BigInt x; x.sign = 1;
            x.mag.resize(limbs);
            for (auto& w : x.mag) w = rng();
            if (rng() % 3 != 0) x.mag.back() |= 1ULL << (rng() % 64);  // vary normalization
            if (x.mag.back() == 0) x.mag.back() = 1;
            x.trimSelf();
            return x;
        };
        int la = 1 + int(rng() % 7), lb = 1 + int(rng() % 4);
        BigInt a = mk(la), b = mk(lb);
        if (cmp(a, b) < 0) std::swap(a, b);
        checkDivVsBinary(a, b);
        checkDivVsBinary(a, a);
        checkDivVsBinary(a, BigInt::fromU64(uint64_t(rng() % 1000 + 1)));
        BigInt bb = b; bb.mulSmallInPlace(uint64_t(rng() % 100 + 1));
        BigInt p = a * bb;
        checkDivVsBinary(p, bb);
        checkDivVsBinary(p, a);
    }
    auto rnd = [&](int limbs) {
        BigInt x;
        x.sign = 1;
        x.mag.resize(limbs);
        for (auto& v : x.mag) v = rng();
        x.mag.back() |= 1ULL;
        x.trimSelf();
        return x;
    };
    for (int it = 0; it < 2000; ++it) {
        BigInt a = rnd(1 + int(rng() % 6));
        BigInt b = rnd(1 + int(rng() % 4));
        BigInt p = a * b;
        // p / b == a exactly
        BigInt q, r;
        BigInt::divmodPos(p, b, q, r);
        if (!(q == a) || !r.isZero()) { std::printf("div exact FAIL\n"); return 1; }
        // general divmod identity
        BigInt x = rnd(1 + int(rng() % 6));
        BigInt::divmodPos(x, b, q, r);
        if (!(q * b + r == x) || r >= b || r.signum() < 0) { std::printf("divmod identity FAIL\n"); return 1; }
        // decimal roundtrip
        BigInt neg = -a;
        if (!(BigInt::fromString(neg.toString()) == neg)) { std::printf("decimal roundtrip FAIL\n"); return 1; }
        // add/sub identities
        if (!((a + b) - b == a) || !((a - b) + b == a)) { std::printf("add/sub FAIL\n"); return 1; }
        if (!((a + neg) == BigInt())) { std::printf("neg FAIL\n"); return 1; }
    }
    // known value checks
    if (BigInt(100).toString() != "100") return 1;
    if (BigInt::fromString("123456789012345678901234567890") * BigInt::fromString("98765432109876543210") !=
        BigInt::fromString("12193263113702179522496570642237463801111263526900")) { std::printf("known mul FAIL\n"); return 1; }
    // 100! exact toString
    BigInt f(1);
    for (int i = 2; i <= 100; ++i) f.mulSmallInPlace(uint64_t(i));
    if (f.toString() != "93326215443944152681699238856266700490715968264381621468592963895217599993229915608941463976156518286253697920827223758251185210916864000000000000000000000000") {
        std::printf("100! FAIL: %s\n", f.toString().c_str()); return 1;
    }
    std::printf("bigint selftest OK\n");
    return 0;
}
