#pragma once
#include <windows.h>
#include <string>

class KeyWindow
{
public:
    bool Create(HINSTANCE hInstance);
    void Show(int nCmdShow);

    bool IsAuthenticated() const { return authenticated_; }
    bool IsFinished() const { return finished_; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK StatusProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR);
    static LRESULT CALLBACK EditProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR);

    void OnCreate();
    void OnPaint();
    void OnLogin();
    void SetStatusText(const wchar_t* text, COLORREF color);
    void CreateAppFonts();
    void CreateControls();
    void DrawGradientButton(LPDRAWITEMSTRUCT dis, COLORREF c1, COLORREF c2, bool hover);
    void DrawCloseButton(LPDRAWITEMSTRUCT dis, bool hover);

    std::wstring ToWide(const std::string& s);
    std::string ToUtf8(const std::wstring& ws);
    std::string GetHWID();
    std::string HttpRequest(const std::wstring& method, const std::wstring& path, const std::string& body = "");
    bool CheckKeyOnline(const std::string& key);
    bool Contains(const std::string& text, const std::string& value);

private:
    HWND hwnd_ = nullptr;
    HWND editKey_ = nullptr;
    HWND btnLogin_ = nullptr;
    HWND btnClose_ = nullptr;
    HWND txtStatus_ = nullptr;

    HFONT fontTitle_ = nullptr;
    HFONT fontNormal_ = nullptr;
    HFONT fontSmall_ = nullptr;

    COLORREF statusColor_ = RGB(154, 154, 154);

    bool dragging_ = false;
    POINT dragStartMouse_{};
    POINT dragStartWindow_{};

    bool authenticated_ = false;
    bool finished_ = false;

    std::wstring host_ = L"eybnsivxwrfnudlzxuni.supabase.co";
    std::string apiKey_ = "sb_publishable_AsnpWt8BU6p9xp2JFl7zfA_uWkUOFfy";
};