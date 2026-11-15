#include <string.h>
#include <unity.h>

#include "model/dosing.h"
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
    a.ts = 1756300320u;
    a.type = ParamType::NO3;
    a.value = 12.5f;

    char line[96];
    int n = a.toCsv(line, sizeof(line));
    TEST_ASSERT_TRUE(n > 0);

    Record b;
    TEST_ASSERT_TRUE(Record::fromCsv(line, b));
    TEST_ASSERT_EQUAL_UINT32(a.id, b.id);
    TEST_ASSERT_EQUAL_UINT32(a.ts, b.ts);
    TEST_ASSERT_EQUAL(a.type, b.type);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, a.value, b.value);
}

void test_record_csv_format() {
    Record a;
    a.id = 1;
    a.ts = 0;
    a.type = ParamType::KH;
    a.value = 8.0f;

    char line[96];
    a.toCsv(line, sizeof(line));
    // son alan (eski not) bos - eski surum de okuyabilir
    TEST_ASSERT_EQUAL_STRING("1;0;0;8.0000;", line);
}

// Eski surumun yazdigi notlu satirlar hala okunur, not yok sayilir.
void test_record_reads_legacy_note() {
    Record b;
    TEST_ASSERT_TRUE(Record::fromCsv("7;100;2;1350.0000;aksam olcumu", b));
    TEST_ASSERT_EQUAL_UINT32(7, b.id);
    TEST_ASSERT_EQUAL_UINT32(100, b.ts);
    TEST_ASSERT_EQUAL(ParamType::MG, b.type);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1350.0f, b.value);
}

void test_record_out_of_range_ts() {
    Record b;
    TEST_ASSERT_TRUE(Record::fromCsv("3;-5;0;8.0000;", b));
    TEST_ASSERT_EQUAL_UINT32(0, b.ts);
}

void test_record_rejects_garbage() {
    Record b;
    TEST_ASSERT_FALSE(Record::fromCsv("", b));
    TEST_ASSERT_FALSE(Record::fromCsv("not-a-record", b));
    TEST_ASSERT_FALSE(Record::fromCsv("1;2;99;3.0;x", b));  // gecersiz type
    TEST_ASSERT_FALSE(Record::fromCsv("1;2;3", b));         // eksik alan
}

// ---- dosing ----

void test_product_table_consistency() {
    TEST_ASSERT_TRUE(productCount() > 0);
    int perParam[static_cast<int>(ParamType::COUNT)] = {};
    for (int i = 0; i < productCount(); ++i) {
        const Product* p = product(i);
        TEST_ASSERT_NOT_NULL(p);
        TEST_ASSERT_TRUE(isDosable(p->param));
        TEST_ASSERT_NOT_NULL(p->brand);
        TEST_ASSERT_NOT_NULL(p->name);
        TEST_ASSERT_TRUE(p->mlPer100L > 0.0f);
        ++perParam[static_cast<int>(p->param)];
    }
    TEST_ASSERT_TRUE(perParam[static_cast<int>(ParamType::KH)] > 0);
    TEST_ASSERT_TRUE(perParam[static_cast<int>(ParamType::CA)] > 0);
    TEST_ASSERT_TRUE(perParam[static_cast<int>(ParamType::MG)] > 0);
    TEST_ASSERT_NULL(product(-1));
    TEST_ASSERT_NULL(product(kProductCustom));
    TEST_ASSERT_NULL(product(productCount()));
}

void test_dose_ml() {
    // Aquaforest KH Plus New: 20 ml / 100 L / +1 dKH, 300 L, 7.2 -> 8.3
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 66.0f, doseMl(7.2f, 8.3f, 20.0f, 300));
    // Aquaforest Ca Plus New: 0.5 ml / 100 L / +1 ppm, 300 L, 400 -> 430
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 45.0f, doseMl(400.0f, 430.0f, 0.5f, 300));
}

void test_dose_ml_no_dose() {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, doseMl(8.3f, 8.3f, 20.0f, 300));   // hedefte
    TEST_ASSERT_EQUAL_FLOAT(0.0f, doseMl(9.0f, 8.3f, 20.0f, 300));   // hedef ustu
    TEST_ASSERT_EQUAL_FLOAT(0.0f, doseMl(7.0f, 8.3f, 0.0f, 300));    // urun yok
    TEST_ASSERT_EQUAL_FLOAT(0.0f, doseMl(7.0f, 8.3f, 20.0f, 0));     // hacim yok
}

void test_dosable_params() {
    TEST_ASSERT_TRUE(isDosable(ParamType::KH));
    TEST_ASSERT_TRUE(isDosable(ParamType::CA));
    TEST_ASSERT_TRUE(isDosable(ParamType::MG));
    TEST_ASSERT_FALSE(isDosable(ParamType::NO3));
    TEST_ASSERT_FALSE(isDosable(ParamType::PO4));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_param_table_consistency);
    RUN_TEST(test_status_thresholds);
    RUN_TEST(test_units);
    RUN_TEST(test_format_value_precision);
    RUN_TEST(test_record_roundtrip);
    RUN_TEST(test_record_csv_format);
    RUN_TEST(test_record_reads_legacy_note);
    RUN_TEST(test_record_out_of_range_ts);
    RUN_TEST(test_record_rejects_garbage);
    RUN_TEST(test_product_table_consistency);
    RUN_TEST(test_dose_ml);
    RUN_TEST(test_dose_ml_no_dose);
    RUN_TEST(test_dosable_params);
    return UNITY_END();
}
