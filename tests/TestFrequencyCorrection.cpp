// Copyright (c) 2027 Terry Reinert
// SPDX-License-Identifier: BSL-1.0

#include <SoapySDR/Device.hpp>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#define CHECK_EQUAL(actual, expected) \
    do \
    { \
        const double a(actual), e(expected); \
        if (a != e) \
        { \
            std::printf("FAIL line %d: %s is %f, expected %f\n", __LINE__, #actual, a, e); \
            return false; \
        } \
    } while (false)

static const double CENTER = 100e6;
static const double PPM = 50.0;

//stores component values and relies on the default overall tuning
class TestDevice : public SoapySDR::Device
{
public:
    explicit TestDevice(const std::vector<std::string> &components): _components(components) {}

    std::vector<std::string> listFrequencies(const int, const size_t) const override
    {
        return _components;
    }

    void setFrequency(const int, const size_t, const std::string &name, const double value,
        const SoapySDR::Kwargs &) override
    {
        _values[name] = value;
        _writes[name]++;
    }

    double getFrequency(const int, const size_t, const std::string &name) const override
    {
        const auto it = _values.find(name);
        return (it == _values.end()) ? 0.0 : it->second;
    }

    SoapySDR::RangeList getFrequencyRange(const int, const size_t,
        const std::string &name) const override
    {
        if (name == "RF") return {SoapySDR::Range(10e6, 1e9)};
        if (name == "BB") return {SoapySDR::Range(-1e6, 1e6)};
        return {SoapySDR::Range(-1000, 1000)};
    }

    int writes(const std::string &name) const
    {
        const auto it = _writes.find(name);
        return (it == _writes.end()) ? 0 : it->second;
    }

private:
    std::vector<std::string> _components;
    std::map<std::string, double> _values;
    std::map<std::string, int> _writes;
};

static double component(const SoapySDR::Device &device, const std::string &name)
{
    return device.getFrequency(SOAPY_SDR_RX, 0, name);
}

static bool testTuningKeepsCorrection(const std::vector<std::string> &components)
{
    TestDevice impl(components);
    SoapySDR::Device &device = impl;
    device.setFrequencyCorrection(SOAPY_SDR_RX, 0, PPM);
    device.setFrequency(SOAPY_SDR_RX, 0, CENTER);
    device.setFrequency(SOAPY_SDR_RX, 0, CENTER, {{"CORR", "DEFAULT"}});
    device.setFrequency(SOAPY_SDR_RX, 0, CENTER, {{"CORR", "IGNORE"}});
    CHECK_EQUAL(device.getFrequencyCorrection(SOAPY_SDR_RX, 0), PPM);
    CHECK_EQUAL(impl.writes("CORR"), 1);
    CHECK_EQUAL(component(device, "RF"), CENTER);
    CHECK_EQUAL(device.getFrequency(SOAPY_SDR_RX, 0), CENTER);
    return true;
}

static bool testExplicitCorrection(void)
{
    TestDevice impl({"RF", "CORR", "BB"});
    SoapySDR::Device &device = impl;
    device.setFrequency(SOAPY_SDR_RX, 0, CENTER, {{"CORR", "50"}, {"OFFSET", "1e5"}});
    CHECK_EQUAL(component(device, "CORR"), PPM);
    CHECK_EQUAL(component(device, "RF"), CENTER + 1e5);
    CHECK_EQUAL(component(device, "BB"), -1e5);
    CHECK_EQUAL(device.getFrequency(SOAPY_SDR_RX, 0), CENTER);
    return true;
}

static bool testUnlistedCorrection(void)
{
    TestDevice impl({"RF", "BB"});
    SoapySDR::Device &device = impl;
    device.setFrequency(SOAPY_SDR_RX, 0, CENTER, {{"CORR", "50"}});
    CHECK_EQUAL(impl.writes("CORR"), 0);
    return true;
}

static bool testRangeExcludesCorrection(void)
{
    TestDevice impl({"RF", "BB", "CORR"});
    const SoapySDR::Device &device = impl;
    const auto ranges = device.getFrequencyRange(SOAPY_SDR_RX, 0);
    CHECK_EQUAL(ranges.size(), 1);
    CHECK_EQUAL(ranges.front().minimum(), 9e6);
    CHECK_EQUAL(ranges.front().maximum(), 1001e6);
    return true;
}

static bool testArgsInfo(void)
{
    //without a second tunable component there is nothing to compensate an offset
    TestDevice rfOnly({"RF", "CORR"});
    const auto rfArgs = rfOnly.getFrequencyArgsInfo(SOAPY_SDR_RX, 0);
    CHECK_EQUAL(rfArgs.size(), 1);
    CHECK_EQUAL(rfArgs[0].key == "CORR", true);
    CHECK_EQUAL(rfArgs[0].units == "PPM", true);

    TestDevice full({"RF", "CORR", "BB"});
    const auto args = full.getFrequencyArgsInfo(SOAPY_SDR_RX, 0);
    CHECK_EQUAL(args.size(), 3);
    CHECK_EQUAL(args[0].key == "OFFSET", true);
    CHECK_EQUAL(args[0].range.maximum(), 1e6);
    CHECK_EQUAL(args[2].units == "Hz", true);
    return true;
}

int main(void)
{
    bool ok = true;
    ok = testTuningKeepsCorrection({"RF", "CORR"}) && ok;
    ok = testTuningKeepsCorrection({"RF", "BB", "CORR"}) && ok;
    ok = testTuningKeepsCorrection({"CORR", "RF", "BB"}) && ok;
    ok = testExplicitCorrection() && ok;
    ok = testUnlistedCorrection() && ok;
    ok = testRangeExcludesCorrection() && ok;
    ok = testArgsInfo() && ok;
    std::printf("%s\n", ok ? "DONE" : "FAILED");
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
