#pragma once

#include <atlstr.h>
#include <windows.h>
#include <gdiplus.h>

class CGdiPlusBitmap
{
public:
    CGdiPlusBitmap() : m_bitmap(nullptr) {}
    virtual ~CGdiPlusBitmap();

    void Empty();
    operator Gdiplus::Bitmap*() const { return m_bitmap; }
    Gdiplus::Bitmap* GetBitmap() const { return m_bitmap; }

protected:
    Gdiplus::Bitmap* m_bitmap;
};

class CGdiPlusBitmapResource : public CGdiPlusBitmap
{
public:
    CGdiPlusBitmapResource() : m_bufferHandle(nullptr) {}
    virtual ~CGdiPlusBitmapResource();

    void Empty();
    bool Load(UINT resourceId, LPCWSTR resourceType, HMODULE instanceHandle);
    bool Load(LPCWSTR resourceName, LPCWSTR resourceType, HMODULE instanceHandle);

private:
    HGLOBAL m_bufferHandle;
};

HBITMAP CreateDimmedBitmap(HBITMAP sourceBitmapHandle, float alphaScale);
int GetEncoderClsid(LPCWSTR mimeType, CLSID* classIdentifier);
bool SaveBitmapToFile(HBITMAP hBitmap, ATL::CStringW filePath, ATL::CStringW mimeType);
bool SaveBitmapWithQuality(HBITMAP hBitmap, ATL::CStringW filePath, ATL::CStringW mimeType, ULONG quality);
bool SaveBitmapUsingSettings(HBITMAP hBitmap, ATL::CStringW filePath, ATL::CStringW mimeType);
bool SaveThumbnailJpeg(HBITMAP hBitmap, ATL::CStringW thumbnailPath, int thumbnailWidth, int thumbnailHeight);
void FillRoundedRectangle(Gdiplus::Graphics* graphics, Gdiplus::Brush* brush, int radius, float x, float y, float w, float h);
ATL::CStringW GenerateTemporaryScreenshotPath(ATL::CStringW extension);
