#include "Strings.hh"

namespace ra {
namespace util {

_Use_decl_annotations_
std::string& String::TrimLineEnding(std::string& str) noexcept
{
    if (!str.empty())
    {
        if (str.back() == '\n')
            str.pop_back();
        if (str.back() == '\r')
            str.pop_back();
    }

    return str;
}

_Use_decl_annotations_
std::wstring& String::Trim(std::wstring& str)
{
    while (!str.empty() && IsSpace(str.back()))
        str.pop_back();

    size_t nIndex = 0;
    while (nIndex < str.length() && IsSpace(str.at(nIndex)))
        ++nIndex;

    if (nIndex > 0)
        str.erase(0, nIndex);

    return str;
}

_Use_decl_annotations_
std::wstring& String::NormalizeLineEndings(std::wstring& str)
{
    size_t nIndex = 0;
    do
    {
        nIndex = str.find('\n', nIndex);
        if (nIndex == std::wstring::npos)
            break;

        if (nIndex == 0 || str.at(nIndex - 1) != '\r')
            str.insert(str.begin() + nIndex++, '\r');

        ++nIndex;
    } while (true);

    return str;
}

_Use_decl_annotations_
const std::wstring String::FormatDateTime(time_t when)
{
    struct tm tm;
    if (localtime_s(&tm, &when) == 0)
    {
        wchar_t buffer[64];
        if (std::wcsftime(buffer, sizeof(buffer) / sizeof(buffer[0]), L"%a %e %b %Y %H:%M:%S", &tm) > 0)
            return std::wstring(buffer);
    }

    return std::to_wstring(when);
}

_Use_decl_annotations_
const std::wstring String::FormatDate(time_t when)
{
    struct tm tm;
    if (localtime_s(&tm, &when) == 0)
    {
        wchar_t buffer[64];
        if (std::wcsftime(buffer, sizeof(buffer) / sizeof(buffer[0]), L"%a %e %b %Y", &tm) > 0)
            return std::wstring(buffer);
    }

    return std::to_wstring(when);
}

_Use_decl_annotations_
const std::wstring String::FormatDateRecent(time_t when)
{
    auto now = std::time(nullptr);

    struct tm tm;
    if (localtime_s(&tm, &now) == 0)
        now = now - (static_cast<time_t>(tm.tm_hour) * 60 * 60) - (static_cast<time_t>(tm.tm_min) * 60) - tm.tm_sec; // round to midnight

    const auto days = (now + (60 * 60 * 24) - when) / (60 * 60 * 24);

    if (days < 1)
        return L"Today";
    if (days < 2)
        return L"Yesterday";
    if (days <= 30)
        return Printf(L"%u days ago", days);

    struct tm tm_when;
    if (localtime_s(&tm_when, &when) != 0)
        return Printf(L"%u days ago", days);

    const auto months = (tm.tm_mon + 12 * tm.tm_year) - (tm_when.tm_mon + 12 * tm_when.tm_year);
    if (months < 1)
        return L"This month";
    if (months < 2)
        return L"Last month";
    if (months < 12)
        return Printf(L"%u months ago", months);

    const auto years = tm.tm_year - tm_when.tm_year;
    if (years < 2)
        return L"Last year";

    return Printf(L"%u years ago", years);
}

_Use_decl_annotations_
void String::ReplaceAll(std::string& sString, const std::string_view sMatch, const std::string_view sReplace) noexcept
{
    size_t nIndex = 0;
    size_t nMatch;
    while ((nMatch = sString.find(sMatch, nIndex)) != std::string::npos)
    {
        sString.replace(nMatch, sMatch.size(), sReplace);
        nIndex = nMatch + sReplace.size();
    }
}

_Use_decl_annotations_
void String::MakeLowercase(std::wstring& sString)
{
    std::transform(sString.begin(), sString.end(), sString.begin(), [](wchar_t c) noexcept {
        return gsl::narrow_cast<wchar_t>(std::tolower(c));
    });
}

_Use_decl_annotations_
void String::MakeLowercase(std::string& sString)
{
    std::transform(sString.begin(), sString.end(), sString.begin(), [](wchar_t c) noexcept {
        return gsl::narrow_cast<char>(std::tolower(c));
    });
}

_Use_decl_annotations_
bool String::ContainsCaseInsensitive(std::wstring_view sString, std::wstring_view sMatch) noexcept
{
    auto iter = std::search(
        sString.begin(), sString.end(),
        sMatch.begin(), sMatch.end(),
        [](wchar_t c1, wchar_t c2) noexcept {
            return std::tolower(c1) == std::tolower(c2);
        }
    );

    return (iter != sString.end());
}

std::string String::EncodeBase64(const std::string& sString)
{
    constexpr char base64EncTable[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    std::string sEncoded;
    sEncoded.reserve(((sString.length() + 2) / 3) * 4 + 1);

    const size_t nLength = sString.length();
    size_t i = 0;
    while (i < nLength)
    {
        GSL_SUPPRESS_BOUNDS4 const uint8_t a = sString[i++];
        GSL_SUPPRESS_BOUNDS4 const uint8_t b = (i < nLength) ? sString[i] : 0; i++;
        GSL_SUPPRESS_BOUNDS4 const uint8_t c = (i < nLength) ? sString[i] : 0; i++;
        const uint32_t merged = (a << 16 | b << 8 | c);

        GSL_SUPPRESS_BOUNDS4 sEncoded.push_back(base64EncTable[(merged >> 18) & 0x3F]);
        GSL_SUPPRESS_BOUNDS4 sEncoded.push_back(base64EncTable[(merged >> 12) & 0x3F]);
        GSL_SUPPRESS_BOUNDS4 sEncoded.push_back(base64EncTable[(merged >> 6) & 0x3F]);
        GSL_SUPPRESS_BOUNDS4 sEncoded.push_back(base64EncTable[(merged) & 0x3F]);
    }

    if (i > nLength)
    {
        sEncoded.pop_back();
        if (i - 1 > nLength)
        {
            sEncoded.pop_back();
            sEncoded.push_back('=');
        }
        sEncoded.push_back('=');
    }

    return sEncoded;
}

std::string String::FormatHex(const uint8_t* pBytes, size_t nBytes)
{
    constexpr char hexTable[] = "0123456789abcdef";
    Expects(pBytes != nullptr);

    std::string sResult(nBytes * 2, '\0');
    char* pOut = sResult.data();
    Expects(pOut != nullptr);

    for (; nBytes > 0; --nBytes, ++pBytes)
    {
        GSL_SUPPRESS_BOUNDS4
        {
            *pOut++ = hexTable[(*pBytes >> 4) & 0x0F];
            *pOut++ = hexTable[*pBytes & 0x0F];
        }
    }

    return sResult;
}

_Use_decl_annotations_
bool String::TryParseUInt32(std::wstring_view sValue, uint32_t &nValue, std::wstring* sError, int nBase)
{
    nValue = 0;

    if (sValue.empty())
        return true;

    if (sValue.front() == '-')
    {
        if (sError)
            *sError = L"Negative values are not allowed";
        return false;
    }
    else if (sValue.front() == '+')
    {
        if (sValue.length() > 1)
            sValue = sValue.substr(1);
    }

    if (nBase == 0)
    {
        if (sValue.size() > 2 && sValue.front() == '0' && (sValue.at(1) == 'x' || sValue.at(1) == 'X'))
        {
            sValue = sValue.substr(2);
            nBase = 16;
        }
        else
        {
            nBase = 10;
        }
    }
    else if (nBase == 16 && sValue.size() > 2 && sValue.front() == '0' && (sValue.at(1) == 'x' || sValue.at(1) == 'X'))
    {
        sValue = sValue.substr(2);
    }

    uint64_t nParsedValue = 0;
    for (const auto c : sValue)
    {
        if (nParsedValue > 0xFFFFFFFF)
            break;

        if (c >= L'0' && c <= L'9')
        {
            nParsedValue *= nBase;
            nParsedValue += (gsl::narrow_cast<uint64_t>(c) - L'0');
            continue;
        }

        if (nBase == 16)
        {
            if (c >= L'a' && c <= L'f')
            {
                nParsedValue <<= 4;
                nParsedValue |= (gsl::narrow_cast<uint64_t>(c) - L'a' + 10);
                continue;
            }
            else if (c >= 'A' && c <= L'F')
            {
                nParsedValue <<= 4;
                nParsedValue |= (gsl::narrow_cast<uint64_t>(c) - L'A' + 10);
                continue;
            }

            if (sError)
                *sError = L"Only values that can be represented as hexadecimal are allowed";
            return false;
        }

        if (sError)
            *sError = L"Only values that can be represented as decimal are allowed";
        return false;
    }

    if (nParsedValue > 0xFFFFFFFF)
    {
        if (sError)
            *sError = (nBase == 10) ? L"Value cannot exceed 4294967295" : L"Value cannot exceed FFFFFFFF";
        return false;
    }

    nValue = gsl::narrow_cast<uint32_t>(nParsedValue);
    return true;
}

_Use_decl_annotations_
bool String::TryParseFloat(std::wstring_view sValue, float& fValue, std::wstring* sError)
{
    fValue = 0.0f;

    if (sValue.empty())
        return true;

    bool bValid = false;
    float fParsedValue = 0.0f;

    constexpr size_t STACK_SIZE = 16;
    if (sValue.length() < STACK_SIZE)
    {
        // Most strings will be short. Just copy onto stack space.
        std::array<wchar_t, STACK_SIZE> sBuffer;
        memcpy(sBuffer.data(), sValue.data(), sValue.length() * sizeof(wchar_t));
        sBuffer.at(sValue.length()) = '\0';

        wchar_t* pEnd = nullptr;
        fParsedValue = std::wcstof(sBuffer.data(), &pEnd);
        bValid = !pEnd || *pEnd == '\0';
    }
    else
    {
        // Longer strings need to be copied to heap.
        std::wstring sLongerBuffer(sValue);

        wchar_t* pEnd = nullptr;
        fParsedValue = std::wcstof(sLongerBuffer.data(), &pEnd);
        bValid = !pEnd || *pEnd == '\0';
    }

    if (!bValid)
    {
        if (sError)
            *sError = L"Only values that can be represented as floating point numbers are allowed";
        return false;
    }

    fValue = fParsedValue;
    return true;
}

bool String::CompactFloat(std::wstring& sValue, size_t nMaxLength)
{
    if (sValue.length() <= nMaxLength)
        return true;

    // If there's no decimal portion, bail.
    const auto nDecimalIndex = sValue.find_first_of(L".,");
    if (nDecimalIndex == std::wstring::npos)
        return false;

    // Don't modify the exponent
    auto nExponentIndex = sValue.find(L'e', nDecimalIndex);
    if (nExponentIndex == std::wstring::npos)
        nExponentIndex = sValue.length();

    // If we can't keep at least two digits after the decimal, don't compact.
    const auto nDecimalPrecision = nExponentIndex - nDecimalIndex - 1;
    const auto nExcess = sValue.length() - nMaxLength;
    if (nExcess + 2 > nDecimalPrecision)
        return false;

    // NOTE: this should round, but bubbling up 9.99999999 to 10.00 is harder than just leaving it at 9.99999
    const auto nTrimIndex = nExponentIndex - nExcess;
    sValue.erase(nTrimIndex, nExponentIndex - nTrimIndex);
    return true;
}

} // namespace util
} // namespace ra
