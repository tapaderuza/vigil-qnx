/* Reproducible, bounded parser mutation smoke test. Run with ASan/UBSan. SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../src/core/vitals.h"

static uint32_t seed = 4242;

static uint32_t next_random(void)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

int main(void)
{
    static const char *const bodies[] = {
        "VGVIT,1,72,98,14,122,36.8,A,0,2,1",
        "VGVIT,8,300,100,100,400,45.0,U,1",
        "VGVIT,1,NaN,Inf,-1,401,19.9,,",
        "VGVIT,1,,,,,,,",
        "GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,"
    };
    unsigned parsed = 0, accepted = 0;
    for (unsigned i = 0; i < 50000; i++) {
        char input[512];
        const char *body = bodies[(i / 5) % (sizeof(bodies) / sizeof(*bodies))];
        size_t n = (size_t)snprintf(input, sizeof(input), "$%s*%02X", body, vg_nmea_xor(body, strlen(body)));
        switch (i % 5) {
        case 0:
            n = next_random() % (n + 1);
            break;
        case 1:
            input[next_random() % n] = (char)next_random();
            break;
        case 2:
            n = next_random() % sizeof(input);
            for (size_t j = 0; j < n; j++) input[j] = (char)next_random();
            break;
        case 3:
            input[n++] = '\0';
            input[n++] = (char)next_random();
            break;
        default:
            break;
        }
        vg_nmea_t nmea;
        vg_sample_t sample;
        if (vg_nmea_parse(input, n, &nmea) != VG_NMEA_OK) continue;
        parsed++;
        if (!vg_sample_parse(&nmea, &sample)) continue;
        accepted++;
        assert(sample.bed >= 1 && sample.bed <= VG_MAX_BEDS && nmea.checksum_present);
        assert((sample.epoch == 0) == (sample.sequence == 0));
    }
    assert(parsed > 0 && accepted > 0);
    printf("Parser mutation: 50000 inputs, seed 4242, %u NMEA parses, %u vital samples\n", parsed, accepted);
}
