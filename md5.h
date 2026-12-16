// ============================================================================
//  md5.h  -  Ham bam MD5 (RFC 1321) rut gon cho chuoi NGAN (< 56 byte).
//  ---------------------------------------------------------------------------
//  Vi mat khau brute-force thuong ngan (<= ~10 ky tu), toan bo thong diep vua
//  trong 1 block 64 byte, nen o day chi xu ly DUNG 1 block cho gon va nhanh.
//  KHONG dung cho du lieu dai (file, chuoi > 55 byte).
//
//  MD5 = ham 1 chieu: tinh hash tu chuoi thi de, di nguoc thi khong co cong
//  thuc -> muon "pha" phai thu tung ung vien (brute-force).
//  Luu y: MD5 da bi pha ve va cham, KHONG dung cho bao mat that; o day chi
//  dung lam doi tuong nghien cuu hieu nang song song.
// ============================================================================
#ifndef MD5_H
#define MD5_H
#include <cstdint>
#include <cstring>

namespace md5 {

// Bang hang so K[i] = floor(2^32 * |sin(i+1)|) - dinh nghia trong chuan MD5.
static const uint32_t K[64] = {
0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,
0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,
0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,
0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,
0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391};

// Bang so bit xoay trai cho tung buoc.
static const int S[64] = {
7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,
5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,
6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21};

// Xoay trai (rotate left) 32-bit - phep co ban cua MD5.
inline uint32_t rol(uint32_t x, int c) { return (x << c) | (x >> (32 - c)); }

// ----------------------------------------------------------------------------
//  hash: bam msg[0..len-1] (len < 56) -> 16 byte digest ghi vao out[16].
// ----------------------------------------------------------------------------
inline void hash(const char* msg, int len, uint8_t out[16]) {
    // 1) Chuan bi 1 block 64 byte: [thong diep][0x80][0..0][do dai bit - 8 byte]
    uint8_t buf[64];
    memset(buf, 0, 64);
    memcpy(buf, msg, len);
    buf[len] = 0x80;                       // bit '1' danh dau het thong diep
    uint64_t bits = (uint64_t)len * 8;     // do dai tinh bang bit...
    memcpy(buf + 56, &bits, 8);            // ...ghi vao 8 byte cuoi (little-endian)

    // 2) Chia block thanh 16 word 32-bit M[0..15].
    uint32_t M[16];
    memcpy(M, buf, 64);

    // 3) 64 vong bien doi tren 4 thanh ghi trang thai A,B,C,D.
    uint32_t A = 0x67452301, B = 0xefcdab89, C = 0x98badcfe, D = 0x10325476;
    for (int i = 0; i < 64; i++) {
        uint32_t F; int g;
        if      (i < 16) { F = (B & C) | (~B & D);  g = i; }              // vong 1
        else if (i < 32) { F = (D & B) | (~D & C);  g = (5*i + 1) & 15; } // vong 2
        else if (i < 48) { F = B ^ C ^ D;           g = (3*i + 5) & 15; } // vong 3
        else             { F = C ^ (B | ~D);        g = (7*i) & 15; }     // vong 4
        F = F + A + K[i] + M[g];
        A = D; D = C; C = B;               // xoay vong cac thanh ghi
        B = B + rol(F, S[i]);
    }

    // 4) Cong trang thai cuoi voi hang so khoi tao -> digest.
    uint32_t v[4] = { A + 0x67452301u, B + 0xefcdab89u,
                      C + 0x98badcfeu, D + 0x10325476u };
    memcpy(out, v, 16);
}

// So sanh 2 digest 16 byte. Tra true neu trung (tim thay mat khau).
inline bool equal16(const uint8_t* x, const uint8_t* y) { return memcmp(x, y, 16) == 0; }

} // namespace md5
#endif // MD5_H
