#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "shelly.h"

#define PHASE(n, v, a, w) "\"" n "_voltage\":" v ",\"" n "_current\":" a ",\"" n "_act_power\":" w \
    ",\"" n "_aprt_power\":1,\"" n "_pf\":0.9,\"" n "_freq\":50.0"

static void test_gen2(void)
{
    shelly_reading_t value = {0};
    assert(shelly_parse_gen2("{\"id\":0," PHASE("a", "231.4", "6.82", "1512.0") ","
        PHASE("b", "228.9", "2.41", "-487.2") "," PHASE("c", "234.0", "1.36", "268")
        ",\"n_current\":null,\"total_current\":10.59,\"total_act_power\":1292.8}", &value));
    assert(value.valid && fabsf(value.phase[0].voltage - 231.4f) < 0.01f);
    assert(fabsf(value.phase[1].power + 487.2f) < 0.01f);
    assert(fabsf(value.phase[2].current - 1.36f) < 0.01f);
    assert(fabsf(value.total_power - 1292.8f) < 0.1f);

    assert(shelly_parse_gen2("{" PHASE("a", "231.4", "6.82", "1512") ","
        PHASE("b", "null", "null", "null") "," PHASE("c", "234", "1", "2")
        ",\"total_act_power\":null}", &value));
    assert(isnan(value.phase[1].voltage) && isnan(value.total_power));
    assert(!isnan(value.phase[0].power));

    /* A real Shelly Pro 3EM reply, firmware 2.2.x. */
    assert(shelly_parse_gen2("{\"id\":0,\"a_current\":3.129,\"a_voltage\":226.1,"
        "\"a_act_power\":464.7,\"a_aprt_power\":708.4,\"a_pf\":0.66,\"a_freq\":50.0,"
        "\"b_current\":1.749,\"b_voltage\":229.8,\"b_act_power\":400.9,\"b_aprt_power\":402.6,"
        "\"b_pf\":0.99,\"b_freq\":50.0,\"c_current\":1.135,\"c_voltage\":206.9,"
        "\"c_act_power\":141.2,\"c_aprt_power\":235.1,\"c_pf\":0.60,\"c_freq\":50.0,"
        "\"n_current\":null,\"total_current\":6.013,\"total_act_power\":1006.782,"
        "\"total_aprt_power\":1346.161, \"user_calibrated_phase\":[]}", &value));
    assert(fabsf(value.phase[2].voltage - 206.9f) < 0.01f);
    assert(fabsf(value.total_power - 1006.782f) < 0.01f);

    const char *invalid[] = {
        "", "not json", "{}", "[]", "{\"code\":404,\"message\":\"No handler\"}",
        "{" PHASE("a", "231.4", "6.82", "1512") ",\"total_act_power\":1512}",
        "{" PHASE("a", "\"231\"", "1", "1") "," PHASE("b", "1", "1", "1") ","
            PHASE("c", "1", "1", "1") ",\"total_act_power\":3}",
        "{" PHASE("a", "1e99", "1", "1") "," PHASE("b", "1", "1", "1") ","
            PHASE("c", "1", "1", "1") ",\"total_act_power\":3}",
    };
    value.total_power = 7;
    for (unsigned i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        assert(!shelly_parse_gen2(invalid[i], &value));
        assert(value.total_power == 7);
    }
    puts("PASS: Gen2 replies, unknown values and malformed input");
}

static void test_gen1(void)
{
    shelly_reading_t value = {0};
    assert(shelly_parse_gen1("{\"wifi_sta\":{\"connected\":true},\"emeters\":["
        "{\"power\":1512.1,\"pf\":0.96,\"current\":6.82,\"voltage\":231.4,\"is_valid\":true},"
        "{\"power\":487,\"pf\":0.88,\"current\":2.41,\"voltage\":228.9,\"is_valid\":true},"
        "{\"power\":268,\"pf\":0.84,\"current\":1.36,\"voltage\":234,\"is_valid\":false}],"
        "\"total_power\":2267.1}", &value));
    assert(fabsf(value.phase[0].power - 1512.1f) < 0.1f && isnan(value.phase[2].voltage));
    assert(isnan(value.total_power));
    assert(!shelly_parse_gen1("{\"emeters\":[],\"total_power\":0}", &value));
    assert(!shelly_parse_gen1("{\"total_power\":0}", &value));
    puts("PASS: Gen1 replies");
}

int main(void)
{
    test_gen2();
    test_gen1();
    return 0;
}
