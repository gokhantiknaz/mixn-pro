#include <string.h>
#include <unity.h>

#include "model/parameter.h"
#include "model/record.h"

using namespace mixn;

void setUp() {}
void tearDown() {}

// ---- parameter ----

void test_param_table_consistency() {
    for (int i = 0; i < static_cast<int>(ParamType::COUNT); ++i) {
        const ParamInfo& p = paramInfo(static_cast<ParamType>(i));
        TEST_ASSERT_EQUAL_INT(i, static_cast<int>(p.type));
        TEST_ASSERT_NOT_NULL(p.code);
        TEST_ASSERT_TRUE(p.idealLow < p.idealHigh);
        TEST_ASSERT_TRUE(p.step > 0.0f);
        TEST_ASSERT_TRUE(p.minValue <= p.defaultValue && p.defaultValue <= p.maxValue);
    }
}

void test_status_thresholds() {
    TEST_ASSERT_EQUAL(Status::Low,   paramStatus(ParamType::CA, 300.0f));
    TEST_ASSERT_EQUAL(Status::Ideal, paramStatus(ParamType::CA, 420.0f));
    TEST_ASSERT_EQUAL(Status::High,  paramStatus(ParamType::CA, 500.0f));
    // sinir degerleri ideal sayilir
    TEST_ASSERT_EQUAL(Status::Ideal, paramStatus(ParamType::KH, 7.0f));
    TEST_ASSERT_EQUAL(Status::Ideal, paramStatus(ParamType::KH, 11.0f));
    TEST_ASSERT_EQUAL(Status::Low,   paramStatus(ParamType::KH, 6.0f));
    TEST_ASSERT_EQUAL(Status::Low,   paramStatus(ParamType::PO4, 0.0f));
    TEST_ASSERT_EQUAL(Status::High,  paramStatus(ParamType::PO4, 0.5f));
}

void test_units() {
    TEST_ASSERT_EQUAL(Unit::DKH, paramInfo(ParamType::KH).unit);
    TEST_ASSERT_EQUAL(Unit::PPM, paramInfo(ParamType::CA).unit);
    TEST_ASSERT_EQUAL(Unit::PPM, paramInfo(ParamType::PO4).unit);
    TEST_ASSERT_EQUAL_STRING("dKH", unitLabel(Unit::DKH));
    TEST_ASSERT_EQUAL_STRING("ppm", unitLabel(Unit::PPM));
}

void test_format_value_precision() {
    char buf[16];
    formatValue(ParamType::PO4, 0.05f, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("0.05", buf);
    formatValue(ParamType::CA, 420.0f, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("420", buf);
    formatValue(ParamType::KH, 8.3f, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("8.3", buf);
}

// ---- record ----

void test_record_roundtrip() {
    Record a;
    a.id = 42;
    a.ts = 1756300320LL;
    a.type = ParamType::NO3;
    a.value = 12.5f;
    strcpy(a.note, "aksam olcumu");

    char line[96];
    int n = a.toCsv(line, sizeof(line));
    TEST_ASSERT_TRUE(n > 0);

    Record b;
    TEST_ASSERT_TRUE(Record::fromCsv(line, b));
    TEST_ASSERT_EQUAL_UINT32(a.id, b.id);
    TEST_ASSERT_EQUAL_INT64(a.ts, b.ts);
    TEST_ASSERT_EQUAL(a.type, b.type);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, a.value, b.value);
    TEST_ASSERT_EQUAL_STRING(a.note, b.note);
}

void test_record_empty_note() {
    Record a;
    a.id = 1;
    a.ts = 0;
    a.type = ParamType::KH;
    a.value = 8.0f;
    a.note[0] = '\0';

    char line[96];
    a.toCsv(line, sizeof(line));

    Record b;
    TEST_ASSERT_TRUE(Record::fromCsv(line, b));
    TEST_ASSERT_EQUAL_STRING("", b.note);
    TEST_ASSERT_EQUAL_INT64(0, b.ts);
}

void test_record_note_sanitized() {
    Record a;
    a.id = 7;
    a.ts = 100;
    a.type = ParamType::MG;
    a.value = 1350.0f;
    strcpy(a.note, "a;b\nc");

    char line[96];
    a.toCsv(line, sizeof(line));

    Record b;
    TEST_ASSERT_TRUE(Record::fromCsv(line, b));
    TEST_ASSERT_EQUAL_STRING("a b c", b.note);
}

void test_record_rejects_garbage() {
    Record b;
    TEST_ASSERT_FALSE(Record::fromCsv("", b));
    TEST_ASSERT_FALSE(Record::fromCsv("not-a-record", b));
    TEST_ASSERT_FALSE(Record::fromCsv("1;2;99;3.0;x", b));  // gecersiz type
    TEST_ASSERT_FALSE(Record::fromCsv("1;2;3", b));         // eksik alan
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_param_table_consistency);
    RUN_TEST(test_status_thresholds);
    RUN_TEST(test_units);
    RUN_TEST(test_format_value_precision);
    RUN_TEST(test_record_roundtrip);
    RUN_TEST(test_record_empty_note);
    RUN_TEST(test_record_note_sanitized);
    RUN_TEST(test_record_rejects_garbage);
    return UNITY_END();
}
