#include "Localizer.h"

#include <atlconv.h>
#include <cstdio>

ATL::CStringW CSimpleLocalizer::ExtractValue(ATL::CStringW data, ATL::CStringW key, ATL::CStringW defaultValue)
{
    ATL::CStringW result = defaultValue;
    if (key.IsEmpty())
    {
        return result;
    }

    int keyPosition = data.Find(key);
    if (keyPosition == -1)
    {
        return result;
    }

    const ATL::CStringW separator(L"=[[");
    int valueStart = keyPosition + key.GetLength() + separator.GetLength();
    if (valueStart < 0 || valueStart >= data.GetLength())
    {
        return result;
    }

    int valueEnd = data.Find(L"]]", valueStart);
    if (valueEnd != -1)
    {
        result = data.Mid(valueStart, valueEnd - valueStart);
    }

    return result;
}

ATL::CStringW CSimpleLocalizer::GetString(ATL::CStringW key, ATL::CStringW defaultValue) const
{
    return ExtractValue(m_localeData, key, defaultValue);
}

bool CLocalizer::LoadFromFile(const ATL::CStringW& filePath)
{
    FILE* filePointer = nullptr;
    if (_wfopen_s(&filePointer, filePath.GetString(), L"rb") != 0 || filePointer == nullptr)
    {
        return false;
    }

    fseek(filePointer, 0, SEEK_END);
    long fileSize = ftell(filePointer);
    fseek(filePointer, 0, SEEK_SET);
    if (fileSize <= 0)
    {
        fclose(filePointer);
        return false;
    }

    char* buffer = static_cast<char*>(calloc(static_cast<size_t>(fileSize) + 2, 1));
    if (!buffer)
    {
        fclose(filePointer);
        return false;
    }

    size_t readBytes = fread(buffer, 1, static_cast<size_t>(fileSize), filePointer);
    fclose(filePointer);

    const char* textStart = buffer;

    if (readBytes >= 3 &&
        static_cast<unsigned char>(buffer[0]) == 0xEF &&
        static_cast<unsigned char>(buffer[1]) == 0xBB &&
        static_cast<unsigned char>(buffer[2]) == 0xBF)
    {
        textStart += 3;
    }

    m_localeData = ATL::CA2W(textStart, CP_UTF8);
    free(buffer);
    return true;
}
