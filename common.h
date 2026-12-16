// ============================================================================
//  common.h
//  ---------------------------------------------------------------------------
//  Hai thu dung chung cho ca 3 phien ban (tuan tu / OpenMP / OpenCL):
//    (1) Bang ky tu (charset) - tap ky tu tao nen mat khau.
//    (2) Anh xa chi so <-> chuoi - bien viec "liet ke moi mat khau" thanh
//        "dem so nguyen", nho do chia viec cho nhieu luong ma KHONG can luu
//        san danh sach mat khau trong bo nho. Day la mau chot de song song hoa.
// ============================================================================
#ifndef COMMON_H
#define COMMON_H
#include <cstdint>
#include <cstring>
#include <string>

// ----------------------------------------------------------------------------
//  Cac bang ky tu chon san.
//  |C| cang lon thi keyspace (|C|^L) cang lon -> bai toan cang nang.
// ----------------------------------------------------------------------------
namespace charset {
    // Tra ve con tro toi bang ky tu; dong thoi tra so ky tu qua tham chieu 'n'.
    inline const char* pick(const std::string& name, int& n) {
        static const char* LOWER    = "abcdefghijklmnopqrstuvwxyz";               // 26
        static const char* LOWERNUM = "abcdefghijklmnopqrstuvwxyz0123456789";     // 36
        static const char* ALNUM    =
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";      // 62
        if (name == "lowernum") { n = 36; return LOWERNUM; }
        if (name == "alnum")    { n = 62; return ALNUM; }
        n = 26; return LOWER;   // mac dinh: chi chu thuong
    }
}

// ----------------------------------------------------------------------------
//  idx_to_str: doi so nguyen 'idx' thanh chuoi do dai L tren bang C.
//
//  Nguyen ly: giong nhu doi so sang he co so 'nc' (= |C|).
//  Vi du charset 26 chu thuong, L=3:
//      idx = 0      -> "aaa"
//      idx = 1      -> "baa"   (ky tu vi tri 0 tang truoc)
//      idx = 26     -> "aba"
//      idx = 26^3-1 -> "zzz"
//
//  Vi phep doi nay tinh duoc DOC LAP cho tung idx, moi luong / work-item chi
//  can nhan mot dai [lo, hi) roi tu dung chuoi, khong dung chung du lieu.
// ----------------------------------------------------------------------------
inline void idx_to_str(uint64_t idx, int L, const char* C, int nc, char* out) {
    for (int i = 0; i < L; i++) {
        out[i] = C[idx % nc];   // "chu so" o vi tri i (chia lay du)
        idx /= nc;              // dich sang vi tri tiep theo
    }
    out[L] = 0;                 // ket thuc chuoi C
}

// ----------------------------------------------------------------------------
//  keyspace_of: kich thuoc khong gian tim kiem = nc^L (so ung vien can duyet).
//  Dung uint64_t vi 36^8 ~ 2,8.10^12 vuot qua pham vi 32-bit.
// ----------------------------------------------------------------------------
inline uint64_t keyspace_of(int L, int nc) {
    uint64_t k = 1;
    for (int i = 0; i < L; i++) k *= (uint64_t)nc;
    return k;
}

#endif // COMMON_H
