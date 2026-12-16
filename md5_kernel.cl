// ============================================================================
//  md5_kernel.cl  -  Kernel OpenCL chay tren GPU (hoac CPU device).
//  ---------------------------------------------------------------------------
//  Mo hinh du lieu song song: GPU phong HANG NGHIN work-item cung luc, moi
//  work-item thu DUNG 1 ung vien (ung voi 1 chi so idx). Vi cac phep thu doc
//  lap, day la mo hinh ly tuong cho kien truc SIMD nhieu nhan cua GPU.
//
//  MD5 phai duoc cai lai bang OpenCL C ngay tren device (host va device khong
//  dung chung ma may). Logic giong het md5.h ban host.
// ============================================================================

// Xoay trai 32-bit.
inline uint rol(uint x, uint c) { return (x << c) | (x >> (32u - c)); }

// LUU Y quan trong: cac mang hang so phai khai bao o PHAM VI CHUONG TRINH
// (constant address space), khong duoc dat ben trong ham thuong -> mot so
// trinh bien dich OpenCL (vd pocl) se bao loi neu dat trong ham.
__constant uint K[64] = {
0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,
0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,
0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,
0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,
0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391};
__constant uint Sr[64] = {
7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,
5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,
6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21};

// ----------------------------------------------------------------------------
//  md5_hash: bam msg[0..len-1] (len < 56) -> 4 word (out[0..3] = A,B,C,D).
//  Giong het ban host, chi khac kieu du lieu OpenCL (uchar/uint).
// ----------------------------------------------------------------------------
void md5_hash(const uchar* msg, int len, uint out[4]) {
    // Dung 1 block 64 byte: [thong diep][0x80][0..0][do dai bit]
    uchar buf[64];
    for (int i = 0; i < 64; i++) buf[i] = 0;
    for (int i = 0; i < len; i++) buf[i] = msg[i];
    buf[len] = 0x80;
    ulong bits = (ulong)len * 8;
    for (int i = 0; i < 8; i++) buf[56 + i] = (uchar)((bits >> (8*i)) & 0xff);

    // Ghep tung 4 byte thanh 1 word 32-bit (little-endian).
    uint M[16];
    for (int i = 0; i < 16; i++)
        M[i] =  (uint)buf[4*i]
             | ((uint)buf[4*i+1] << 8)
             | ((uint)buf[4*i+2] << 16)
             | ((uint)buf[4*i+3] << 24);

    // 64 vong bien doi.
    uint A = 0x67452301, B = 0xefcdab89, C = 0x98badcfe, D = 0x10325476;
    for (int i = 0; i < 64; i++) {
        uint F; int g;
        if      (i < 16) { F = (B & C) | (~B & D);  g = i; }
        else if (i < 32) { F = (D & B) | (~D & C);  g = (5*i + 1) & 15; }
        else if (i < 48) { F = B ^ C ^ D;           g = (3*i + 5) & 15; }
        else             { F = C ^ (B | ~D);        g = (7*i) & 15; }
        F = F + A + K[i] + M[g];
        A = D; D = C; C = B;
        B = B + rol(F, Sr[i]);
    }
    out[0] = A + 0x67452301; out[1] = B + 0xefcdab89;
    out[2] = C + 0x98badcfe; out[3] = D + 0x10325476;
}

// ----------------------------------------------------------------------------
//  Kernel chinh. Host phong kernel voi 'base' la diem bat dau cua chunk hien tai;
//  work-item thu 'get_global_id(0)' -> xu ly chi so idx = base + global_id.
//
//  Tham so:
//    cs, nc, L        : bang ky tu, so ky tu, do dai mat khau
//    keyspace         : tong so ung vien (dung lam gia tri "sentinel" cua found)
//    base             : offset dau chunk
//    t0..t3           : hash muc tieu tach thanh 4 word 32-bit
//    found            : bo dem ket qua (global). Khoi tao = keyspace ("chua thay").
// ----------------------------------------------------------------------------
__kernel void bruteforce(
    __constant char* cs, int nc, int L,
    ulong keyspace, ulong base,
    uint t0, uint t1, uint t2, uint t3,
    __global ulong* found)
{
    ulong idx = base + (ulong)get_global_id(0);
    if (idx >= keyspace) return;             // work-item du (do lam tron work-size)
    if (found[0] != keyspace) return;        // da co ket qua -> khoi tinh (early-exit)

    // Dung chuoi tu chi so (giong idx_to_str ban host).
    uchar s[16];
    ulong x = idx;
    for (int i = 0; i < L; i++) { s[i] = (uchar)cs[x % nc]; x /= nc; }

    // Bam va so sanh 4 word voi hash muc tieu.
    uint h[4];
    md5_hash(s, L, h);
    if (h[0]==t0 && h[1]==t1 && h[2]==t2 && h[3]==t3) {
        // Match la duy nhat (bo qua kha nang va cham hiem gap) nen ghi thang,
        // khong can atomic. Neu muon chac tuyet doi co the dung atomic_min.
        found[0] = idx;
    }
}
