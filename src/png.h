#pragma once
#ifdef _WIN32
#include <windows.h>
#include <wincodec.h>
#include <filesystem>
#include <vector>
#include <stdexcept>
namespace viewer {
template <class T> struct Com {
    T *p = nullptr;
    ~Com() {
        if (p)
            p->Release();
    }
    T **address() { return &p; }
    T *operator->() { return p; }
};
inline void hr(HRESULT value) {
    if (FAILED(value))
        throw std::runtime_error("Windows PNG encoder failed: " + std::to_string(value));
}
inline void png(const std::filesystem::path &file, int w, int h, const std::vector<unsigned char> &rgb) {
    Com<IWICImagingFactory> factory;
    hr(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory,
                        reinterpret_cast<void **>(factory.address())));
    Com<IWICStream> stream;
    hr(factory->CreateStream(stream.address()));
    hr(stream->InitializeFromFilename(file.wstring().c_str(), GENERIC_WRITE));
    Com<IWICBitmapEncoder> encoder;
    hr(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.address()));
    hr(encoder->Initialize(stream.p, WICBitmapEncoderNoCache));
    Com<IWICBitmapFrameEncode> frame;
    hr(encoder->CreateNewFrame(frame.address(), nullptr));
    hr(frame->Initialize(nullptr));
    hr(frame->SetSize(UINT(w), UINT(h)));
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    hr(frame->SetPixelFormat(&format));
    std::vector<unsigned char> data = rgb;
    if (IsEqualGUID(format, GUID_WICPixelFormat24bppBGR)) {
        for (size_t i = 0; i < data.size(); i += 3)
            std::swap(data[i], data[i + 2]);
    } else if (!IsEqualGUID(format, GUID_WICPixelFormat24bppRGB))
        throw std::runtime_error("PNG 24-bit pixel format unavailable");
    hr(frame->WritePixels(UINT(h), UINT(w * 3), UINT(data.size()), data.data()));
    hr(frame->Commit());
    hr(encoder->Commit());
}
} // namespace viewer
#endif
