// AquaWiz yanit cozumleme (model/aquawiz). Ornek yanitlar AquaWiz Notifier'in
// (MIT) belgeleri ve testlerinden; hesap bilgisi icermez.
#include <ArduinoJson.h>
#include <math.h>
#include <string.h>
#include <unity.h>

#include "model/aquawiz.h"

using namespace mixn::aw;

void setUp() {}
void tearDown() {}

namespace {
// 2026-10-08 15:34:19 UTC (Notifier yakalamasindaki latest_time; Detroit 11:34)
constexpr time_t kNow = 1791473659;

DynamicJsonDocument parse(const char* json) {
    DynamicJsonDocument d(8192);
    TEST_ASSERT_EQUAL(DeserializationError::Ok, deserializeJson(d, json).code());
    return d;
}
}  // namespace

void test_graph_rows_parsed_and_sorted() {
    auto d = parse(R"({"results":[
        [1791470059000,{"field22":8545,"field26":125,"field27":8270,"field28":8350}],
        [1791462859000,{"field22":"8312","field26":"0","field27":"8400","field28":"8340"}],
        [1791466459000,{"field22":8401}]
    ]})");
    Reading r[8];
    const int n = parseGraph(d.as<JsonVariantConst>(), kNow, 16, r, 8);
    TEST_ASSERT_EQUAL(3, n);
    TEST_ASSERT_TRUE(r[0].ts < r[1].ts && r[1].ts < r[2].ts);
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, 8.312f, r[0].kh);  // metin deger
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, 8.400f, r[0].ph);
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, 0.0f, r[0].doseMl);  // 0 talep = 0 ml
    TEST_ASSERT_TRUE(isnan(r[1].ph));                      // pH yok
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, 8.545f, r[2].kh);
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, -0.080f, r[2].deltaPh());
    // field26 x ml/dKH / 1000: 125 x 16 / 1000 = 2.0 ml (Notifier v0.8.20 eslesmesi)
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, 2.0f, r[2].doseMl);
    TEST_ASSERT_EQUAL(1791470059, static_cast<long>(r[2].ts));
}

void test_graph_unknown_dose_factor_is_nan() {
    auto d = parse(R"({"results":[[1791470059000,{"field22":8545,"field26":125}]]})");
    Reading r[2];
    TEST_ASSERT_EQUAL(1, parseGraph(d.as<JsonVariantConst>(), kNow, -1, r, 2));
    TEST_ASSERT_TRUE(isnan(r[0].doseMl));
}

void test_graph_rejects_bad_rows() {
    auto d = parse(R"({"stats":[[1791470059000,{"field22":9000}]],"results":[
        {"date":1791470059000,"field22":8100},
        [1791470059000,{"field23":8270}],
        [1791470059000,{"field22":25000}],
        [1791470059000,{"field22":1000}],
        [1791480000000,{"field22":8100}],
        ["2026-10-12T21:44:02Z",{"field22":7771,"field26":187}],
        [1791470059000]
    ]})");
    Reading r[8];
    const int n = parseGraph(d.as<JsonVariantConst>(), kNow + 400 * 86400, 16, r, 8);
    // sadece ISO zamanli satir gecerli; gelecek kontrolu bu "now" ile yok
    // (1791480000 < now) -> o da gecer: KH 8.1
    TEST_ASSERT_EQUAL(2, n);
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, 8.1f, r[0].kh);
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, 7.771f, r[1].kh);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.992f, r[1].doseMl);  // 187 x 16 / 1000
}

void test_graph_future_rejected() {
    auto d = parse(R"({"results":[[1791480000000,{"field22":8100}],[1791470059000,{"field22":8000}]]})");
    Reading r[4];
    TEST_ASSERT_EQUAL(1, parseGraph(d.as<JsonVariantConst>(), kNow, 16, r, 4));
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, 8.0f, r[0].kh);
}

void test_graph_keeps_newest_when_full() {
    auto d = parse(R"({"results":[
        [1791400000000,{"field22":8000}],[1791470000000,{"field22":8300}],
        [1791430000000,{"field22":8100}],[1791450000000,{"field22":8200}],
        [1791450000000,{"field22":8250}]
    ]})");
    Reading r[2];
    TEST_ASSERT_EQUAL(2, parseGraph(d.as<JsonVariantConst>(), kNow, 16, r, 2));
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, 8.25f, r[0].kh);  // ayni zaman -> son gelen
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, 8.3f, r[1].kh);
}

void test_graph_no_results() {
    auto d = parse(R"({"message":"User not owned"})");
    Reading r[2];
    TEST_ASSERT_EQUAL(0, parseGraph(d.as<JsonVariantConst>(), kNow, 16, r, 2));
}

void test_device_info() {
    // Notifier DeviceSummaryLabelTest: serial bir tank etiketi olabilir.
    auto d = parse(R"({"serial":"Lagoon Reef","field5":"16","field6":"3","field8":"8000",
        "field13":"32207","field14":"201","field15":"300","field16":"250","latest_ph":"399",
        "latest_kh":8545,"latest_time":1791473659704})");
    DeviceInfo i;
    TEST_ASSERT_TRUE(parseDeviceInfo(d.as<JsonVariantConst>(), "KH1-00-04091", i));
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, 8.0f, i.khTarget);
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, 0.3f, i.khDeviation);
    TEST_ASSERT_EQUAL(399, i.probeRaw);
    TEST_ASSERT_EQUAL(201, i.remainingMl);
    TEST_ASSERT_EQUAL(250, i.lowSolutionMl);
    TEST_ASSERT_EQUAL(16, i.mlPerDkh);
    TEST_ASSERT_EQUAL(3, i.intervalH);
}

void test_device_info_prefers_matching_serial() {
    auto d = parse(R"({"devices":[{"serial":"KH1-00-11111","field8":9000},
                                  {"serial":"KH1-00-04091","field8":8200}]})");
    DeviceInfo i;
    TEST_ASSERT_TRUE(parseDeviceInfo(d.as<JsonVariantConst>(), "kh1-00-04091", i));
    TEST_ASSERT_FLOAT_WITHIN(0.0005f, 8.2f, i.khTarget);
    TEST_ASSERT_TRUE(isnan(i.khDeviation));
    TEST_ASSERT_EQUAL(-1, i.mlPerDkh);

    auto none = parse(R"({"message":"ok"})");
    TEST_ASSERT_FALSE(parseDeviceInfo(none.as<JsonVariantConst>(), "KH1-00-04091", i));
}

void test_ml_per_dkh_by_model() {
    TEST_ASSERT_EQUAL(16, mlPerDkhFromField5("KH1-00-04091", 16));
    TEST_ASSERT_EQUAL(16, mlPerDkhFromField5("KH2-00-00001", 16123));  // ust 3 hane
    TEST_ASSERT_EQUAL(-1, mlPerDkhFromField5("KH1-00-04091", 0));
    TEST_ASSERT_EQUAL(-1, mlPerDkhFromField5("KH2-00-00001", 999));
}

void test_access_token() {
    char t[64];
    auto a = parse(R"({"access_token":"eyJhbGciOiJIUzI1NiJ9.abcdefghij","tokenExp":123})");
    TEST_ASSERT_TRUE(findAccessToken(a.as<JsonVariantConst>(), t, sizeof(t)));
    TEST_ASSERT_EQUAL_STRING("eyJhbGciOiJIUzI1NiJ9.abcdefghij", t);

    auto b = parse(R"({"token":{"access_token":"eyJhbGciOiJIUzI1NiJ9.klmnopqrst"}})");
    TEST_ASSERT_TRUE(findAccessToken(b.as<JsonVariantConst>(), t, sizeof(t)));
    TEST_ASSERT_EQUAL_STRING("eyJhbGciOiJIUzI1NiJ9.klmnopqrst", t);

    auto c = parse(R"({"token":{"access_token":""}})");  // istek yankisi
    TEST_ASSERT_FALSE(findAccessToken(c.as<JsonVariantConst>(), t, sizeof(t)));

    char small[8];  // sigmiyorsa yazma
    TEST_ASSERT_FALSE(findAccessToken(a.as<JsonVariantConst>(), small, sizeof(small)));
}

void test_iso_roundtrip() {
    char s[32];
    formatIsoUtc(1791473659, s, sizeof(s));
    TEST_ASSERT_EQUAL_STRING("2026-10-08T15:34:19.000Z", s);
    TEST_ASSERT_EQUAL(1791473659, static_cast<long>(parseIso(s)));
    TEST_ASSERT_EQUAL(1791473659, static_cast<long>(parseIso("2026-10-08T15:34:19Z")));
    TEST_ASSERT_EQUAL(1791473659, static_cast<long>(parseIso("2026-10-08T18:34:19+03:00")));
    TEST_ASSERT_EQUAL(0, static_cast<long>(parseIso("08.10.2026")));
    TEST_ASSERT_EQUAL(0, static_cast<long>(parseIso("2026-13-01T00:00:00Z")));
}

void test_next_poll() {
    const time_t t = 1791470059;  // son olcum
    // 5 dk sonra: ilk sorgu T+17
    TEST_ASSERT_EQUAL(t + 17 * 60, static_cast<long>(nextPollTime(t, t + 5 * 60)));
    // T+17'de bulunamadi: T+32
    TEST_ASSERT_EQUAL(t + 32 * 60, static_cast<long>(nextPollTime(t, t + 17 * 60)));
    // T+62 de gecti: 15 dk adim
    TEST_ASSERT_EQUAL(t + 77 * 60, static_cast<long>(nextPollTime(t, t + 63 * 60)));
    // olcum yok: 15 dk sonra
    TEST_ASSERT_EQUAL(t + 900, static_cast<long>(nextPollTime(0, t)));
}

void test_probe_and_login_errors() {
    TEST_ASSERT_EQUAL(96, probeHealthPercent(96));
    TEST_ASSERT_EQUAL(100, probeHealthPercent(399));
    TEST_ASSERT_EQUAL(-1, probeHealthPercent(1000));
    TEST_ASSERT_EQUAL(-2, probeHealthPercent(-1));
    TEST_ASSERT_EQUAL(static_cast<int>(LoginError::UserNotFound),
                      static_cast<int>(classifyLoginError("400 User not found")));
    TEST_ASSERT_EQUAL(static_cast<int>(LoginError::WrongPassword),
                      static_cast<int>(classifyLoginError(R"({"message":"Wrong password"})")));
    TEST_ASSERT_EQUAL(static_cast<int>(LoginError::Other), static_cast<int>(classifyLoginError("")));
}

namespace {
// Saatlik olcumler: [from, to) araliginda, her biri `ml`.
int hourly(Reading* r, int cap, time_t from, time_t to, float ml) {
    int n = 0;
    for (time_t t = from; t < to && n < cap; t += 3600) {
        r[n].ts = t;
        r[n].kh = 8.4f;
        r[n].doseMl = ml;
        ++n;
    }
    return n;
}
}  // namespace

void test_daily_doses() {
    const time_t today = 1791417600;  // 2026-10-08 00:00 (UTC; gun siniri cagirandan)
    static Reading r[200];
    // 3 gun once 12:00'den simdiye (bugun 15:00) kadar saatte 0,5 ml
    const int n = hourly(r, 200, today - 3 * kDayS + 12 * 3600, today + 15 * 3600 + 1, 0.5f);
    DayDose d[5];
    dailyDoses(r, n, today, d, 5);
    TEST_ASSERT_EQUAL(today, d[0].start);
    TEST_ASSERT_EQUAL(today - kDayS, d[1].start);
    TEST_ASSERT_EQUAL(16, d[0].count);  // 00:00..15:00
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 8.0f, d[0].ml);
    TEST_ASSERT_EQUAL(24, d[1].count);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 12.0f, d[1].ml);
    TEST_ASSERT_EQUAL(24, d[2].count);
    TEST_ASSERT_EQUAL(12, d[3].count);  // 12:00'den itibaren
    TEST_ASSERT_EQUAL(0, d[4].count);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, d[4].ml);

    r[n - 1].doseMl = NAN;  // bugunun son olcumunde doz bilinmiyor
    dailyDoses(r, n, today, d, 5);
    TEST_ASSERT_TRUE(isnan(d[0].ml));
    TEST_ASSERT_FALSE(isnan(d[1].ml));
}

void test_avg_daily_dose() {
    static Reading r[200];
    // tam 7 gun, saatte 0,5 ml -> 12 ml/gun (ilk olcum pencere basindan 25 dk sonra)
    int n = hourly(r, 200, kNow - 7 * kDayS + 25 * 60, kNow, 0.5f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 12.0f, avgDailyDose(r, n, kNow, 7));
    // sadece son 2 gunluk veri: kapsanan sureye bol -> yine 12 ml/gun
    n = hourly(r, 200, kNow - 2 * kDayS, kNow, 0.5f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 12.0f, avgDailyDose(r, n, kNow, 7));
    // 6 saatlik veri: ortalama icin az
    n = hourly(r, 200, kNow - 6 * 3600, kNow, 0.5f);
    TEST_ASSERT_TRUE(isnan(avgDailyDose(r, n, kNow, 7)));
    // doz bilinmiyor
    n = hourly(r, 200, kNow - 3 * kDayS, kNow, NAN);
    TEST_ASSERT_TRUE(isnan(avgDailyDose(r, n, kNow, 7)));
    TEST_ASSERT_TRUE(isnan(avgDailyDose(r, 0, kNow, 7)));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_graph_rows_parsed_and_sorted);
    RUN_TEST(test_graph_unknown_dose_factor_is_nan);
    RUN_TEST(test_graph_rejects_bad_rows);
    RUN_TEST(test_graph_future_rejected);
    RUN_TEST(test_graph_keeps_newest_when_full);
    RUN_TEST(test_graph_no_results);
    RUN_TEST(test_device_info);
    RUN_TEST(test_device_info_prefers_matching_serial);
    RUN_TEST(test_ml_per_dkh_by_model);
    RUN_TEST(test_access_token);
    RUN_TEST(test_iso_roundtrip);
    RUN_TEST(test_next_poll);
    RUN_TEST(test_probe_and_login_errors);
    RUN_TEST(test_daily_doses);
    RUN_TEST(test_avg_daily_dose);
    return UNITY_END();
}
