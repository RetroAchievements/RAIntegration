#include "util\Strings.hh"

#include "testutil\CppUnitTest.hh"

namespace ra {
namespace util {

GSL_SUPPRESS_F6 _NODISCARD
static std::string TrimLineEnding(std::string&& str) noexcept
{
    auto sRet{ std::move_if_noexcept(str) };
    return String::TrimLineEnding(sRet);
}

GSL_SUPPRESS_F6 _NODISCARD
static std::wstring Trim(std::wstring&& str) noexcept
{
    auto sRet{ std::move_if_noexcept(str) };
    return String::Trim(sRet);
}

namespace tests {

TEST_CLASS(Strings_Tests)
{
public:
    TEST_METHOD(TestNarrow)
    {
        // ASCII
        Assert::AreEqual(std::string("Test"), String::Narrow("Test"));
        Assert::AreEqual(std::string("Test"), String::Narrow(L"Test"));
        Assert::AreEqual(std::string("Test"), String::Narrow(std::string("Test")));
        Assert::AreEqual(std::string("Test"), String::Narrow(std::wstring(L"Test")));

        // U+1F30F - EARTH GLOBE ASIA-AUSTRALIA
        Assert::AreEqual(std::string("\xF0\x9F\x8C\x8F"), String::Narrow("\xF0\x9F\x8C\x8F"));
        Assert::AreEqual(std::string("\xF0\x9F\x8C\x8F"), String::Narrow(L"\xD83C\xDF0F"));
        Assert::AreEqual(std::string("\xF0\x9F\x8C\x8F"), String::Narrow(std::string("\xF0\x9F\x8C\x8F")));
        Assert::AreEqual(std::string("\xF0\x9F\x8C\x8F"), String::Narrow(std::wstring(L"\xD83C\xDF0F")));
    }

    TEST_METHOD(TestWiden)
    {
        // ASCII
        Assert::AreEqual(std::wstring(L"Test"), String::Widen("Test"));
        Assert::AreEqual(std::wstring(L"Test"), String::Widen(L"Test"));
        Assert::AreEqual(std::wstring(L"Test"), String::Widen(std::string("Test")));
        Assert::AreEqual(std::wstring(L"Test"), String::Widen(std::wstring(L"Test")));
        Assert::AreEqual(std::wstring(L"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!@#$%^&*()-=_+"), String::Widen(std::string("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!@#$%^&*()-=_+")));

        // U+1F30F - EARTH GLOBE ASIA-AUSTRALIA
        Assert::AreEqual(std::wstring(L"\xD83C\xDF0F"), String::Widen("\xF0\x9F\x8C\x8F"));
        Assert::AreEqual(std::wstring(L"\xD83C\xDF0F"), String::Widen(L"\xD83C\xDF0F"));
        Assert::AreEqual(std::wstring(L"\xD83C\xDF0F"), String::Widen(std::string("\xF0\x9F\x8C\x8F")));
        Assert::AreEqual(std::wstring(L"\xD83C\xDF0F"), String::Widen(std::wstring(L"\xD83C\xDF0F")));

        // invalid UTF-8 replaced with placeholder U+FFFD
        Assert::AreEqual(std::wstring(L"T\xFFFDst"), String::Widen("T\xA9st")); // should be \xC3\xA9
    }

    TEST_METHOD(TestTrimLineEnding)
    {
        Assert::AreEqual(std::string("test"), TrimLineEnding(std::string("test")));
        Assert::AreEqual(std::string("test"), TrimLineEnding(std::string("test\r")));
        Assert::AreEqual(std::string("test"), TrimLineEnding(std::string("test\n")));
        Assert::AreEqual(std::string("test"), TrimLineEnding(std::string("test\r\n")));
        Assert::AreEqual(std::string("test\n"), TrimLineEnding(std::string("test\n\n")));
        Assert::AreEqual(std::string("test\r\n"), TrimLineEnding(std::string("test\r\n\r\n")));
    }

    TEST_METHOD(TestTrim)
    {
        Assert::AreEqual(std::wstring(L"test"), Trim(std::wstring(L"test")));
        Assert::AreEqual(std::wstring(L"test"), Trim(std::wstring(L"test \t\r\n")));
        Assert::AreEqual(std::wstring(L"test"), Trim(std::wstring(L" \t\r\ntest")));
        Assert::AreEqual(std::wstring(L"test"), Trim(std::wstring(L" \t\r\ntest \t\r\n")));
        Assert::AreEqual(std::wstring(L"test"), Trim(std::wstring(L"      test     ")));
        Assert::AreEqual(std::wstring(L"test test\r\ntest"), Trim(std::wstring(L"\ttest test\r\ntest\r\n\r\n")));
    }

    TEST_METHOD(TestStringPrintf)
    {
        Assert::AreEqual(std::string("This is a test."), ra::util::String::Printf("This is a %s.", "test"));
        Assert::AreEqual(std::string("1, 2, 3, 4"), ra::util::String::Printf("%d, %u, %zu, %li", 1, 2U, (size_t)3U, 4L));
        Assert::AreEqual(std::string("53.45%"), ra::util::String::Printf("%.2f%%", 53.45f));
        Assert::AreEqual(std::string("Nothing to replace"), ra::util::String::Printf("Nothing to replace"));
        Assert::AreEqual(std::string(), ra::util::String::Printf(""));
        Assert::AreEqual(std::string("'Twas the night before Christmas and all through the house, not a creature was stirring, not even a mouse."), 
            ra::util::String::Printf("'Twas the %s before %s and all through the %s, not a %s was %s, not even a %s.", "night", "Christmas", "house", "creature", "stirring", "mouse"));

        Assert::AreEqual(std::string("01AE"), ra::util::String::Printf("%04X", 0x1AEU));
        Assert::AreEqual(std::string("01ae"), ra::util::String::Printf("%04x", 0x1AEU));
        Assert::AreEqual(std::string("01ae"), ra::util::String::Printf("%04x", 0x1AEUL));
        Assert::AreEqual(std::string("01ae"), ra::util::String::Printf("%0*x", 4, 0x1AEUL));
        Assert::AreEqual(std::string("0080"), ra::util::String::Printf("%04d", 80));
        Assert::AreEqual(std::string("  80"), ra::util::String::Printf("%4d", 80));
        Assert::AreEqual(std::string("Appl"), ra::util::String::Printf("%.4s", "Apple"));
        Assert::AreEqual(std::string("Appl"), ra::util::String::Printf("%.*s", 4, "Apple"));
        Assert::AreEqual(std::string("Apple"), ra::util::String::Printf("%4s", "Apple"));
        Assert::AreEqual(std::string(" Boo"), ra::util::String::Printf("%4s", "Boo"));
        
        Assert::AreEqual(std::string("abc"), ra::util::String::Printf("%c%c%c", 'a', 'b', 'c'));
        Assert::AreEqual(std::string("616263"), ra::util::String::Printf("%02x%02x%02x", 'a', 'b', 'c'));
        Assert::AreEqual(std::string("52E331"), ra::util::String::Printf("%X", 5432113));
        Assert::AreEqual(std::string("52e331"), ra::util::String::Printf("%x", 5432113));
        Assert::AreEqual(std::string("70AF4E"), ra::util::String::Printf("%X", 0b11100001010111101001110));
        Assert::AreEqual(std::string("70af4e"), ra::util::String::Printf("%x", 0b11100001010111101001110));
    }

    TEST_METHOD(TestWStringPrintf)
    {
        Assert::AreEqual(std::wstring(L"This is a test."), ra::util::String::Printf(L"This is a %s.", "test"));
        Assert::AreEqual(std::wstring(L"1, 2, 3, 4"), ra::util::String::Printf(L"%d, %u, %zu, %li", 1, 2U, (size_t)3U, 4L));
        Assert::AreEqual(std::wstring(L"53.45%"), ra::util::String::Printf(L"%.2f%%", 53.45f));
        Assert::AreEqual(std::wstring(L"Nothing to replace"), ra::util::String::Printf(L"Nothing to replace"));
        Assert::AreEqual(std::wstring(), ra::util::String::Printf(L""));
        Assert::AreEqual(std::wstring(L"'Twas the night before Christmas and all through the house, not a creature was stirring, not even a mouse."),
            ra::util::String::Printf(L"'Twas the %s before %s and all through the %s, not a %s was %s, not even a %s.", "night", "Christmas", "house", "creature", "stirring", "mouse"));

        Assert::AreEqual(std::wstring(L"abc"), ra::util::String::Printf(L"%c%c%c", 'a', 'b', 'c'));
        Assert::AreEqual(std::wstring(L"616263"), ra::util::String::Printf(L"%02x%02x%02x", 'a', 'b', 'c'));
    }

    TEST_METHOD(TestStartsWith)
    {
        Assert::IsTrue(String::StartsWith(L"Test", L"Tes"));
        Assert::IsTrue(String::StartsWith(L"Test", L"Test"));
        Assert::IsFalse(String::StartsWith(L"Test", L"Test1"));
        Assert::IsFalse(String::StartsWith(L"Test", L"TES"));
        Assert::IsFalse(String::StartsWith(L"Test", L"est"));
        Assert::IsFalse(String::StartsWith(L"Test", L"1Test"));
    }

    TEST_METHOD(TestEndsWith)
    {
        Assert::IsTrue(String::EndsWith(L"Test", L"est"));
        Assert::IsTrue(String::EndsWith(L"Test", L"Test"));
        Assert::IsFalse(String::EndsWith(L"Test", L"1Test"));
        Assert::IsFalse(String::EndsWith(L"Test", L"EST"));
        Assert::IsFalse(String::EndsWith(L"Test", L"Tes"));
        Assert::IsFalse(String::EndsWith(L"Test", L"Test1"));
    }

    TEST_METHOD(TestContainsCaseInsensitive)
    {
        std::wstring input(L"ThIs Is ThE EnD");

        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"ThIs")));
        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"this")));
        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"THIS")));
        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"ThIs")));
        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"this")));

        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"EnD")));
        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"end")));
        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"END")));
        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"EnD")));
        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"end")));

        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"ThE")));
        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"the")));
        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"THE")));
        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"ThE")));
        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"the")));

        Assert::IsFalse(String::ContainsCaseInsensitive(input, std::wstring(L"cat")));

        Assert::IsTrue(String::ContainsCaseInsensitive(input, std::wstring(L"E E")));
    }

    TEST_METHOD(TestReplaceAll)
    {
        std::string input("One\nTwo\nThree\nFour\n");

        String::ReplaceAll(input, "\n", "\r\n");
        Assert::AreEqual(std::string("One\r\nTwo\r\nThree\r\nFour\r\n"), input);

        String::ReplaceAll(input, "\r\n", " ");
        Assert::AreEqual(std::string("One Two Three Four "), input);

        String::ReplaceAll(input, " T", " t");
        Assert::AreEqual(std::string("One two three Four "), input);

        String::ReplaceAll(input, "X", "Y");
        Assert::AreEqual(std::string("One two three Four "), input);

        String::ReplaceAll(input, "h", "");
        Assert::AreEqual(std::string("One two tree Four "), input);
    }

    TEST_METHOD(TestFormatHex)
    {
        std::array<uint8_t, 32> sData{};
        sData.at(8) = 0xFE;
        sData.at(9) = 0xDC;
        sData.at(10) = 0xBA;
        sData.at(11) = 0x98;
        sData.at(12) = 0x76;
        sData.at(13) = 0x54;
        sData.at(14) = 0x32;
        sData.at(15) = 0x10;
        sData.at(16) = 'a';
        sData.at(17) = 'b';
        sData.at(18) = 'c';

        Assert::AreEqual(std::string("00"), String::FormatHex(&sData.at(0), 1));
        Assert::AreEqual(std::string("00000000"), String::FormatHex(&sData.at(0), 4));
        Assert::AreEqual(std::string("fedcba9876543210"), String::FormatHex(&sData.at(8), 8));
        Assert::AreEqual(std::string("61626300"), String::FormatHex(&sData.at(16), 4));
        Assert::AreEqual(std::string("321061"), String::FormatHex(&sData.at(14), 3));
    }

    TEST_METHOD(TestParseUInt32)
    {
        auto assertParse = [](const std::wstring_view sValue, uint32_t nExpectedValue, int nBase)
        {
            uint32_t nValue;
            std::wstring sError;
            const bool bResult = String::TryParseUInt32(sValue, nValue, &sError, nBase);

            if (!bResult)
                Assert::Fail(sError.c_str());
            else
                Assert::AreEqual(nExpectedValue, nValue, std::wstring(sValue).c_str());

            const auto nValue2 = String::ParseUInt32(sValue, nBase);
            Assert::AreEqual(nExpectedValue, nValue2, std::wstring(sValue).c_str());
        };

        auto assertError = [](const std::wstring_view sValue, int nBase, const std::wstring& sExpectedError)
        {
            uint32_t nValue;
            std::wstring sError;
            const bool bResult = String::TryParseUInt32(sValue, nValue, &sError, nBase);

            if (bResult)
                Assert::Fail(String::Printf(L"ParseUInt32(\"%s\") succeeded with value %u", sValue, nValue).c_str());
            else
                Assert::AreEqual(sExpectedError, sError, std::wstring(sValue).c_str());

            Assert::AreEqual(0U, String::ParseUInt32(sValue, nBase), std::wstring(sValue).c_str());
        };

        assertParse(L"", 0U, 10);
        assertParse(L"", 0U, 16);
        assertParse(L"", 0U, 0);

        assertParse(L"0", 0U, 10);
        assertParse(L"0", 0U, 16);
        assertParse(L"0", 0U, 0);

        assertParse(L"1", 1U, 10);
        assertParse(L"1", 1U, 16);
        assertParse(L"1", 1U, 0);

        assertParse(L"9", 9U, 10);
        assertParse(L"9", 9U, 16);
        assertParse(L"9", 9U, 0);
        assertParse(L"0x9", 9U, 16);
        assertParse(L"0x9", 9U, 0);
        assertError(L"0x9", 10, L"Only values that can be represented as decimal are allowed");

        assertParse(L"23", 23U, 10);
        assertParse(L"23", 0x23U, 16);
        assertParse(L"23", 23U, 0);
        assertParse(L"0x23", 0x23U, 16);
        assertParse(L"0x23", 0x23U, 0);
        assertParse(L"0X23", 0x23U, 16);
        assertParse(L"0X23", 0x23U, 0);

        assertParse(L"0xaf", 0xAFU, 16);
        assertParse(L"0xAF", 0xAFU, 16);
        assertParse(L"0xaf", 0xAFU, 0);
        assertParse(L"0xAF", 0xAFU, 0);

        assertParse(L"0xDeadBeef", 0xDEADBEEFU, 0);

        assertError(L"Banana", 10, L"Only values that can be represented as decimal are allowed");
        assertError(L"Banana", 16, L"Only values that can be represented as hexadecimal are allowed");
        assertError(L"Banana", 0, L"Only values that can be represented as decimal are allowed");

        assertParse(L"4294967295", 4294967295, 10);
        assertParse(L"0xFFFFFFFF", 0xFFFFFFFFU, 16);

        assertError(L"4294967296", 10, L"Value cannot exceed 4294967295");
        assertError(L"0x100000000", 16, L"Value cannot exceed FFFFFFFF");
        assertError(L"99999999999", 0, L"Value cannot exceed 4294967295");

        assertError(L"-1", 0, L"Negative values are not allowed");
        assertError(L"-1", 10, L"Negative values are not allowed");
        assertError(L"-0x1", 16, L"Negative values are not allowed");
        assertError(L"+", 10, L"Only values that can be represented as decimal are allowed");
        assertParse(L"+1", 1, 10);
        assertError(L"++1", 10, L"Only values that can be represented as decimal are allowed");
        assertError(L"^1", 10, L"Only values that can be represented as decimal are allowed");
        assertError(L"*1", 10, L"Only values that can be represented as decimal are allowed");
        assertError(L"~1", 10, L"Only values that can be represented as decimal are allowed");
        assertError(L"1.0", 10, L"Only values that can be represented as decimal are allowed");
    }

    TEST_METHOD(TestParseFloat)
    {
        auto assertParse = [](const std::wstring_view sValue, float fExpectedValue)
        {
            float fValue;
            std::wstring sError;
            const bool bResult = String::TryParseFloat(sValue, fValue, &sError);

            if (!bResult)
                Assert::Fail(sError.c_str());
            else
                Assert::AreEqual(fExpectedValue, fValue, 0.00001f, std::wstring(sValue).c_str());

            const auto fValue2 = String::ParseFloat(sValue);
            Assert::AreEqual(fExpectedValue, fValue2, 0.00001f, std::wstring(sValue).c_str());
        };

        auto assertError = [](const std::wstring_view sValue, const std::wstring& sExpectedError)
        {
            float fValue;
            std::wstring sError;
            const bool bResult = String::TryParseFloat(sValue, fValue, &sError);

            if (bResult)
                Assert::Fail(String::Printf(L"ParseFloat(\"%s\") succeeded with value %f", sValue, fValue).c_str());
            else
                Assert::AreEqual(sExpectedError, sError, std::wstring(sValue).c_str());

            Assert::IsTrue(isnan(String::ParseFloat(sValue)), std::wstring(sValue).c_str());
        };

        assertParse(L"", 0.0f);
        assertParse(L"1.0", 1.0f);
        assertParse(L"-1.0", -1.0f);
        assertParse(L"1", 1.0f);
        assertParse(L"3.14159", 3.14159f);
        assertParse(L"0.125", 0.125f);
        assertParse(L".125", 0.125f);
        assertParse(L"-.125", -0.125f);
        assertParse(L"+.125", 0.125f);
        assertError(L"+", L"Only values that can be represented as floating point numbers are allowed");
        assertError(L"-", L"Only values that can be represented as floating point numbers are allowed");
        assertError(L"1.0b", L"Only values that can be represented as floating point numbers are allowed");

        assertParse(L"1.0000000000000000000000000001", 1.0f);
    }

    TEST_METHOD(TestCompactFloat)
    {
        auto assertCompact = [](std::wstring sValue, const std::wstring& sExpected, size_t nLength)
        {
            const std::wstring sInput = sValue;
            if (sExpected.length() > nLength)
                Assert::IsFalse(String::CompactFloat(sValue, nLength), sInput.c_str());
            else
                Assert::IsTrue(String::CompactFloat(sValue, nLength), sInput.c_str());

            Assert::AreEqual(sValue, sExpected);
        };

        assertCompact(L"0.0", L"0.0", 8);
        assertCompact(L"-1.234567", L"-1.234567", 4); // 4 is not enough for two digits after decimal
        assertCompact(L"-1.234567", L"-1.23", 5);
        assertCompact(L"1234567.8", L"1234567.8", 8); // 8 is not enough for two digits after decimal
        assertCompact(L"7.5", L"7.5", 8); // two digits after decimal aren't needed if string is short enough
        assertCompact(L"1.3456e10", L"1.3456e10", 6); // 6 is not enough for two digits after decimal
        assertCompact(L"1.3456e10", L"1.34e10", 7);
        assertCompact(L"-1,234567", L"-1,23", 5); // in case locale spits out a comma instead of a period
    }
};


} // namespace tests
} // namespace services
} // namespace ra
