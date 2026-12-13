#pragma once
#include <SDL.h>
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

class Labels {
public:
    std::size_t uploads() const { return uploads_; }
    explicit Labels(SDL_Renderer* renderer) : renderer_(renderer), dc_(CreateCompatibleDC(nullptr)) {}
    ~Labels() { if (dc_) DeleteDC(dc_); }

    void draw(int x, int y, const std::wstring& text, int size, SDL_Color color,
              bool serif = false, bool bold = false) {
        using Key = std::tuple<std::wstring, int, bool, bool>;
        Key key{text, size, serif, bold};
        auto it = std::find_if(cache_.begin(), cache_.end(), [&](const Entry& e) { return e.key == key; });
        if (it == cache_.end()) {
            if (!dc_) return;
            const bool cjk=std::any_of(text.begin(),text.end(),[](wchar_t c){return c>=0x2e80;});
            const wchar_t* face=serif?L"Georgia":cjk?L"Microsoft YaHei UI":L"Segoe UI";
            HFONT font = CreateFontW(-size, 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL, FALSE, FALSE,
                                  FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  ANTIALIASED_QUALITY, DEFAULT_PITCH, face);
            if (!font) return;
            const HGDIOBJ oldFont = SelectObject(dc_, font);
            SIZE extents{};
            GetTextExtentPoint32W(dc_, text.data(), static_cast<int>(text.size()), &extents);
            BITMAPINFO info{};
            info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth = std::max<LONG>(1, extents.cx + 3);
            info.bmiHeader.biHeight = -std::max<LONG>(1, extents.cy + 2);
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            info.bmiHeader.biCompression = BI_RGB;
            void* rawPixels{};
            const HBITMAP bitmap = CreateDIBSection(dc_, &info, DIB_RGB_COLORS, &rawPixels, nullptr, 0);
            Entry entry{std::move(key), {nullptr, SDL_DestroyTexture},
                        static_cast<int>(info.bmiHeader.biWidth), static_cast<int>(-info.bmiHeader.biHeight)};
            if (bitmap) {
                const HGDIOBJ oldBitmap = SelectObject(dc_, bitmap);
                auto* pixels = static_cast<std::uint32_t*>(rawPixels);
                std::fill_n(pixels, entry.width * entry.height, 0U);
                SetBkMode(dc_, TRANSPARENT);
                SetTextColor(dc_, RGB(255,255,255));
                TextOutW(dc_, 0, 0, text.data(), static_cast<int>(text.size()));
                GdiFlush();
                for (int i = 0; i < entry.width * entry.height; ++i)
                    pixels[i] = ((pixels[i] & 0xffU) << 24U) | 0x00ffffffU;
                entry.texture.reset(SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32,
                                    SDL_TEXTUREACCESS_STATIC, entry.width, entry.height));
                if (entry.texture) {
                    SDL_UpdateTexture(entry.texture.get(), nullptr, pixels, entry.width * 4);
                    SDL_SetTextureBlendMode(entry.texture.get(), SDL_BLENDMODE_BLEND);
                }
                SelectObject(dc_, oldBitmap);
                DeleteObject(bitmap);
            }
            SelectObject(dc_, oldFont);
            DeleteObject(font);
            if (!entry.texture) return;
            if (cache_.size() >= 128) cache_.erase(cache_.begin());
            cache_.push_back(std::move(entry));
            ++uploads_;
            it = std::prev(cache_.end());
        }
        SDL_SetTextureColorMod(it->texture.get(), color.r, color.g, color.b);
        SDL_Rect target{x, y, it->width, it->height};
        SDL_RenderCopy(renderer_, it->texture.get(), nullptr, &target);
    }
private:
    struct Entry {
        std::tuple<std::wstring, int, bool, bool> key;
        std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture;
        int width, height;
    };
    SDL_Renderer* renderer_;
    HDC dc_;
    std::vector<Entry> cache_;
    std::size_t uploads_{};
};
