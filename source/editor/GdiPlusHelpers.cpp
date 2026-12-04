#include "GdiPlusHelpers.h"
#include "CommonUtilities.h"

#include <objbase.h>
#include <cmath>
#include <cstring>

#pragma comment(lib, "gdiplus.lib")

CGdiPlusBitmap::~CGdiPlusBitmap()
{
    Empty();
}

void CGdiPlusBitmap::Empty()
{
    delete m_bitmap;
    m_bitmap = nullptr;
}

CGdiPlusBitmapResource::~CGdiPlusBitmapResource()
{
    Empty();
}

void CGdiPlusBitmapResource::Empty()
{
    CGdiPlusBitmap::Empty();
    if (m_bufferHandle != nullptr)
    {
        ::GlobalUnlock(m_bufferHandle);
        ::GlobalFree(m_bufferHandle);
        m_bufferHandle = nullptr;
    }
}

bool CGdiPlusBitmapResource::Load(UINT resourceId, LPCWSTR resourceType, HMODULE instanceHandle)
{
    return Load(MAKEINTRESOURCEW(resourceId), resourceType, instanceHandle);
}

bool CGdiPlusBitmapResource::Load(LPCWSTR resourceName, LPCWSTR resourceType, HMODULE instanceHandle)
{
    Empty();

    HRSRC resourceHandle = ::FindResourceW(instanceHandle, resourceName, resourceType);
    if (!resourceHandle) return false;

    DWORD imageSize = ::SizeofResource(instanceHandle, resourceHandle);
    if (!imageSize) return false;

    HGLOBAL hLoaded = ::LoadResource(instanceHandle, resourceHandle);
    const void* pResData = ::LockResource(hLoaded);
    if (!pResData) return false;

    m_bufferHandle = ::GlobalAlloc(GMEM_MOVEABLE, imageSize);
    if (!m_bufferHandle) return false;

    void* bufferPointer = ::GlobalLock(m_bufferHandle);
    if (bufferPointer)
    {
        memcpy(bufferPointer, pResData, imageSize);
        IStream* pStream = nullptr;
        if (::CreateStreamOnHGlobal(m_bufferHandle, FALSE, &pStream) == S_OK)
        {
            m_bitmap = Gdiplus::Bitmap::FromStream(pStream);
            pStream->Release();
            if (m_bitmap != nullptr)
            {
                if (m_bitmap->GetLastStatus() == Gdiplus::Ok)
                {
                    return true;
                }
                delete m_bitmap;
                m_bitmap = nullptr;
            }
        }
        ::GlobalUnlock(m_bufferHandle);
    }

    ::GlobalFree(m_bufferHandle);
    m_bufferHandle = nullptr;
    return false;
}

HBITMAP CreateDimmedBitmap(HBITMAP sourceBitmapHandle, float alphaScale)
{
    BITMAP bitmapInfo = {};
    int w = 0;
    int h = 0;
    if (::GetObjectW(sourceBitmapHandle, sizeof(bitmapInfo), &bitmapInfo) != 0)
    {
        w = bitmapInfo.bmWidth;
        h = bitmapInfo.bmHeight;
    }

    Gdiplus::Bitmap src(sourceBitmapHandle, nullptr);

    Gdiplus::ColorMatrix cm = {{
        { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f, alphaScale, 0.0f },
        { 0.0f, 0.0f, 0.0f, 0.0f, 1.0f }
    }};

    Gdiplus::ImageAttributes attributes;
    attributes.SetColorMatrix(&cm, Gdiplus::ColorMatrixFlagsDefault, Gdiplus::ColorAdjustTypeBitmap);

    Gdiplus::Bitmap dst(w, h, src.GetPixelFormat());
    Gdiplus::Graphics graphics(&dst);
    graphics.DrawImage(&src, Gdiplus::Rect(0, 0, w, h), 0, 0, w, h, Gdiplus::UnitPixel, &attributes);

    HBITMAP outputBitmapHandle = nullptr;
    dst.GetHBITMAP(Gdiplus::Color::Black, &outputBitmapHandle);
    return outputBitmapHandle;
}

int GetEncoderClsid(LPCWSTR mimeType, CLSID* classIdentifier)
{
    UINT count = 0;
    UINT size = 0;
    Gdiplus::GetImageEncodersSize(&count, &size);
    if (size == 0)
    {
        return -1;
    }

    auto* codecInfoArray = static_cast<Gdiplus::ImageCodecInfo*>(malloc(size));
    if (!codecInfoArray)
    {
        return -1;
    }

    Gdiplus::GetImageEncoders(count, size, codecInfoArray);
    int found = -1;
    for (UINT i = 0; i < count; ++i)
    {
        if (wcscmp(codecInfoArray[i].MimeType, mimeType) == 0)
        {
            *classIdentifier = codecInfoArray[i].Clsid;
            found = static_cast<int>(i);
            break;
        }
    }

    free(codecInfoArray);
    return found;
}

bool SaveBitmapToFile(HBITMAP hBitmap, ATL::CStringW filePath, ATL::CStringW mimeType)
{
    Gdiplus::Bitmap bmp(hBitmap, nullptr);
    CLSID clsid = {};
    if (GetEncoderClsid(mimeType, &clsid) < 0)
    {
        return false;
    }
    return bmp.Save(filePath, &clsid, nullptr) == Gdiplus::Ok;
}

bool SaveBitmapWithQuality(HBITMAP hBitmap, ATL::CStringW filePath, ATL::CStringW mimeType, ULONG quality)
{
    Gdiplus::Bitmap bmp(hBitmap, nullptr);
    CLSID clsid = {};
    if (GetEncoderClsid(mimeType, &clsid) < 0)
    {
        return false;
    }

    Gdiplus::EncoderParameters parameters = {};
    parameters.Count = 1;
    parameters.Parameter[0].Guid = Gdiplus::EncoderQuality;
    parameters.Parameter[0].Type = Gdiplus::EncoderParameterValueTypeLong;
    parameters.Parameter[0].NumberOfValues = 1;
    parameters.Parameter[0].Value = &quality;

    return bmp.Save(filePath, &clsid, &parameters) == Gdiplus::Ok;
}

bool SaveBitmapUsingSettings(HBITMAP hBitmap, ATL::CStringW filePath, ATL::CStringW mimeType)
{
    if (mimeType == L"image/jpeg")
    {
        DWORD quality = lightshot::RegistryReadDword(L"JpegQuality", 90);
        if (quality < 50 || quality > 100)
        {
            quality = 90;
        }
        return SaveBitmapWithQuality(hBitmap, filePath, mimeType, quality);
    }
    return SaveBitmapToFile(hBitmap, filePath, mimeType);
}

bool SaveThumbnailJpeg(HBITMAP hBitmap, ATL::CStringW thumbnailPath, int thumbnailWidth, int thumbnailHeight)
{
    Gdiplus::Bitmap src(hBitmap, nullptr);
    int sourceWidth = static_cast<int>(src.GetWidth());
    int sourceHeight = static_cast<int>(src.GetHeight());
    if (sourceWidth <= 0 || sourceHeight <= 0)
    {
        return false;
    }

    int drawWidth = thumbnailWidth;
    int drawHeight = thumbnailHeight;
    float drawX = 0.0f;
    float drawY = 0.0f;

    if (sourceHeight < sourceWidth)
    {
        drawHeight = static_cast<int>(floor(static_cast<double>(sourceHeight * thumbnailWidth) / static_cast<double>(sourceWidth)));
        drawY = static_cast<float>(thumbnailHeight / 2 - drawHeight / 2);
    }
    else
    {
        drawWidth = static_cast<int>(floor(static_cast<double>(sourceWidth * thumbnailHeight) / static_cast<double>(sourceHeight)));
        drawX = static_cast<float>(thumbnailWidth / 2 - drawWidth / 2);
    }

    Gdiplus::Bitmap dst(thumbnailWidth, thumbnailHeight, PixelFormat24bppRGB);
    Gdiplus::Graphics graphics(&dst);
    graphics.DrawImage(
        &src,
        Gdiplus::RectF(drawX, drawY, static_cast<float>(drawWidth), static_cast<float>(drawHeight)),
        0.0f,
        0.0f,
        static_cast<float>(sourceWidth),
        static_cast<float>(sourceHeight),
        Gdiplus::UnitPixel);

    CLSID clsid = {};
    if (GetEncoderClsid(L"image/jpeg", &clsid) < 0)
    {
        return false;
    }

    ULONG quality = 90;
    Gdiplus::EncoderParameters parameters = {};
    parameters.Count = 1;
    parameters.Parameter[0].Guid = Gdiplus::EncoderQuality;
    parameters.Parameter[0].Type = Gdiplus::EncoderParameterValueTypeLong;
    parameters.Parameter[0].NumberOfValues = 1;
    parameters.Parameter[0].Value = &quality;

    return dst.Save(thumbnailPath, &clsid, &parameters) == Gdiplus::Ok;
}

void FillRoundedRectangle(Gdiplus::Graphics* graphics, Gdiplus::Brush* brush, int radius, float x, float y, float w, float h)
{
    Gdiplus::Unit oldUnit = graphics->GetPageUnit();
    graphics->SetPageUnit(Gdiplus::UnitPixel);

    int diameter = radius * 2;
    if (w < static_cast<float>(diameter)) diameter = static_cast<int>(w);
    if (h < static_cast<float>(diameter)) diameter = static_cast<int>(h);

    float arcSize = static_cast<float>(diameter);
    Gdiplus::GraphicsPath path;
    path.AddArc(x, y, arcSize, arcSize, 180.0f, 90.0f);

    float cornerSize = arcSize;
    if (diameter == 20)
    {
        cornerSize = arcSize + 1.0f;
        w -= 1.0f;
        h -= 1.0f;
    }

    float rightX = (w - arcSize - 1.0f) + x;
    path.AddArc(rightX, y, cornerSize, cornerSize, 270.0f, 90.0f);

    float bottomY = (h - arcSize - 1.0f) + y;
    path.AddArc(rightX, bottomY, cornerSize, cornerSize, 0.0f, 90.0f);
    path.AddArc(x, bottomY, cornerSize, cornerSize, 90.0f, 90.0f);
    path.CloseFigure();

    graphics->FillPath(brush, &path);
    graphics->SetPageUnit(oldUnit);
}

ATL::CStringW GenerateTemporaryScreenshotPath(ATL::CStringW extension)
{
    wchar_t temporaryDirectory[MAX_PATH + 2] = {};
    if (::GetTempPathW(MAX_PATH, temporaryDirectory) == 0)
    {
        return L"";
    }

    wchar_t tempFile[MAX_PATH + 2] = {};
    if (::GetTempFileNameW(temporaryDirectory, L"lgt", 0, tempFile) == 0)
    {
        return L"";
    }

    return ATL::CStringW(tempFile) + extension;
}
