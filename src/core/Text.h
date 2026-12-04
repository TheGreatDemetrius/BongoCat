#pragma once

#include <string>

// Resource strings are displayed, never used as printf formats: a translation
// with the wrong conversion specifier would otherwise read an argument that is
// not there.
namespace Text {

// Replaces the first "%u" in `format` with `value` and collapses "%%" to "%".
// Everything else, including other "%" sequences, is copied unchanged, so a
// damaged translation shows the placeholder instead of reading memory.
inline std::wstring Count(const std::wstring& format, unsigned int value)
{
    const std::wstring number = std::to_wstring(value);

    std::wstring result;
    result.reserve(format.size() + number.size());

    bool replaced = false;
    for (size_t i = 0; i < format.size(); ++i)
    {
        const wchar_t character = format[i];
        if (character == L'%' && i + 1 < format.size())
        {
            const wchar_t next = format[i + 1];
            if (next == L'u' && !replaced)
            {
                result += number;
                replaced = true;
                ++i;
                continue;
            }
            if (next == L'%')
            {
                result += L'%';
                ++i;
                continue;
            }
        }
        result += character;
    }

    return result;
}

} // namespace Text
