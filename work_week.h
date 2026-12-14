#pragma once
#include <stdint.h>

namespace week {
// Work days numbered 1 (Monday) to 7 (Sunday). Each row is ordered
// from entry level to the top job. The game uses zero-based ranks.
constexpr uint8_t days(int digits) {
    return digits ? (1u << (digits % 10 - 1)) | days(digits / 10) : 0;
}
#define ROW(a,b,c,d,e,f,g,h,i,j) {days(a),days(b),days(c),days(d),days(e),days(f),days(g),days(h),days(i),days(j)}
constexpr uint8_t calendar[][10] = {
    {}, // no job
    ROW(12346,23457,13567,12356,12345,12345,12345,1345,1245,1234), // Business
    ROW(34567,24567,13567,34567,23456,14567,34567,4567,2456,456), // Entertainment
    ROW(23467,23457,12467,12345,14567,34567,12345,12345,23456,1567), // Law enforcement
    ROW(23567,24567,14567,12345,12345,12345,13567,12345,4567,2456), // Crime
    ROW(23457,12467,23567,13467,12567,12345,12345,12345,1234,2345), // Medicine
    ROW(24567,12467,34567,12345,12567,12345,12345,12345,2345,1234), // Military
    ROW(24567,12346,12345,14567,12345,12345,12345,1245,2345,1234), // Politics
    ROW(23567,13567,14567,13567,14567,1567,1567,1567,1567,234), // Pro athlete
    ROW(12346,23457,12467,12345,23567,13567,12345,13567,2345,234), // Science
    ROW(13467,23456,13567,12467,34567,14567,2346,3567,1467,567), // X-Treme
    {}, // 11 reserved
    ROW(23567,12345,34567,34567,24567,13567,4567,3567,2456,567), // Musician
    ROW(23457,23567,34567,13567,1567,12567,1567,1567,234,567), // Slacker
    ROW(14567,23567,13467,24567,13456,23567,1357,2467,1456,357), // Paranormal
    ROW(23457,13567,12356,23456,13457,12345,12345,2345,1245,1234), // Journalism
    ROW(23456,13567,14567,23457,12345,12345,1245,1345,2345,135), // Hacker
    ROW(23456,13456,14567,23567,12345,23456,13456,2456,1234,246), // Fashion
    ROW(12345,12345,12345,12345,12345,12345,12345,12345,12345,12345), // Education
    ROW(23567,14567,13467,23456,12457,12346,23456,12345,1346,1234), // Animal care
    ROW(23467,24567,12567,34567,13567,34567,13567,1567,4567,234), // Culinary
    ROW(34567,23567,14567,34567,24567,13567,34567,4567,3567,567) // Circus
};
#undef ROW

inline int mask(int job, int rank) {
    return unsigned(job) < sizeof(calendar)/sizeof(calendar[0]) && unsigned(rank) < 10
        ? calendar[job][rank] : 0;
}
inline int today(uint16_t day) { return day % 7; }
inline bool scheduled(int work, int weekday) { return (work & (1 << weekday)) != 0; }

// Offsets from the Cooking skill bar in the game's logical pixels.
// The bottom line belongs to the promotion requirements at every rank.
struct Strip { int left, pitch; };
constexpr Strip strip(unsigned titleLength, int availableRight) {
    if (titleLength <= 14) return {-151,12};
    // Leave six pixels after the 40-pixel bar. On narrow layouts the
    // clickable salary still gives the full schedule.
    if (availableRight >= 46+6*12+7) return {46,12};
    if (availableRight >= 46+6*9+7) return {46,9};
    return {0,0};
}

// The portal compares the current hour with the shift's start minus two
// (warning), minus one (pickup), or plus one (attendance).
inline int shiftDay(int day, int hour, int untilStart) {
    int start = hour + untilStart;
    return (day + 7 + (start >= 24) - (start < 0)) % 7;
}
}
