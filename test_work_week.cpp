#include <assert.h>
#include <stdio.h>
#include "work_week.h"

int main() {
    using namespace week;
    static_assert(strip(sizeof("Senior Manager")-1,110).left==-151);
    static_assert(strip(sizeof("Chief of Hospital Staff")-1,125).left>40);
    for (int width=0;width<=300;++width) {
        auto s=strip(25,width);
        if (s.pitch) assert(s.left>40 && s.left+6*s.pitch+7<=width);
        else assert(width<107);
    }
    int ranks = 0;
    for (int job = -1; job <= 22; ++job) {
        assert(!mask(job,-1) && !mask(job,10));
        for (int rank = 0; rank < 10; ++rank) {
            int work = mask(job,rank);
            if (job <= 0 || job == 11 || job > 21) {
                assert(!work);
                continue;
            }
            ++ranks;
            int shifts = 0;
            for (int day = 0; day < 7; ++day) {
                bool due = scheduled(work,today(day));
                shifts += due;
                assert(due == scheduled(work,today(day + 7)));
                for (int start = 0; start < 24; ++start) {
                    // Confirm that every event uses the date the shift starts.
                    for (int delta = -1; delta <= 2; ++delta) {
                        int event = (day + 7)*24 + start - delta;
                        int date = shiftDay(today(event/24),event%24,delta);
                        assert(date == today(day));
                        assert(scheduled(work,date) == due);
                    }
                }
            }
            assert(shifts >= 3 && shifts <= 5);
        }
    }
    assert(ranks == 200);
    assert(mask(1,9)==days(1234));
    assert(mask(5,3)==days(13467));
    assert(!scheduled(mask(1,4),5) && scheduled(mask(5,3),5));
    assert(today(0)==0 && today(1)==1 && today(6)==6 && today(7)==0);
    puts("200 ranks, 7 weekdays, 24 start hours and midnight boundaries passed.");
}
