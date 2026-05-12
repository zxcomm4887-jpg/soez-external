#include "keywindow.h"

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <winhttp.h>
#include <wincrypt.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "crypt32.lib")

#define ID_EDIT_KEY     1001
#define ID_BTN_LOGIN    1002
#define ID_BTN_CLOSE    1003
#define ID_TXT_STATUS   1004

bool KeyWindow::Create(HINSTANCE hInstance)
{
    INITCOMMONCONTROLSEX icc = {};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = KeyWindow::WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"SoezLoginWindow";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);

    RegisterClassW(&wc);

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);

    hwnd_ = CreateWindowExW(
        0,
        wc.lpszClassName,
        L"SO EZ LOGIN",
        WS_POPUP | WS_VISIBLE,
        (screenW - 430) / 2,
        (screenH - 270) / 2,
        430,
        270,
        nullptr,
        nullptr,
        hInstance,
        this
    );

    return hwnd_ != nullptr;
}

void KeyWindow::Show(int nCmdShow)
{
    ShowWindow(hwnd_, nCmdShow);
    UpdateWindow(hwnd_);
}

void KeyWindow::OnCreate()
{
    CreateAppFonts();
    CreateControls();

    SetWindowSubclass(txtStatus_, KeyWindow::StatusProc, 1, (DWORD_PTR)this);
    SetWindowSubclass(editKey_, KeyWindow::EditProc, 1, (DWORD_PTR)this);
}

void KeyWindow::CreateAppFonts()
{
    fontTitle_ = CreateFontW(
        20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, VARIABLE_PITCH, L"Segoe UI");

    fontNormal_ = CreateFontW(
        16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, VARIABLE_PITCH, L"Segoe UI");

    fontSmall_ = CreateFontW(
        14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, VARIABLE_PITCH, L"Segoe UI");
}

void KeyWindow::CreateControls()
{
    editKey_ = CreateWindowExW(
        WS_EX_CLIENTEDGE,
        L"EDIT",
        L"",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        70, 86, 280, 34,
        hwnd_,
        (HMENU)ID_EDIT_KEY,
        GetModuleHandleW(nullptr),
        nullptr
    );

    btnLogin_ = CreateWindowExW(
        0,
        L"BUTTON",
        L"LOGIN",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        70, 136, 280, 36,
        hwnd_,
        (HMENU)ID_BTN_LOGIN,
        GetModuleHandleW(nullptr),
        nullptr
    );

    btnClose_ = CreateWindowExW(
        0,
        L"BUTTON",
        L"X",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        392, 5, 30, 30,
        hwnd_,
        (HMENU)ID_BTN_CLOSE,
        GetModuleHandleW(nullptr),
        nullptr
    );

    txtStatus_ = CreateWindowExW(
        0,
        L"STATIC",
        L"WAITING...",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        70, 184, 280, 20,
        hwnd_,
        (HMENU)ID_TXT_STATUS,
        GetModuleHandleW(nullptr),
        nullptr
    );

    SendMessageW(editKey_, WM_SETFONT, (WPARAM)fontNormal_, TRUE);
    SendMessageW(btnLogin_, WM_SETFONT, (WPARAM)fontNormal_, TRUE);
    SendMessageW(btnClose_, WM_SETFONT, (WPARAM)fontNormal_, TRUE);
    SendMessageW(txtStatus_, WM_SETFONT, (WPARAM)fontSmall_, TRUE);

    SetFocus(editKey_);
}

void KeyWindow::SetStatusText(const wchar_t* text, COLORREF color)
{
    statusColor_ = color;
    SetWindowTextW(txtStatus_, text);
    InvalidateRect(txtStatus_, nullptr, TRUE);
}

std::wstring KeyWindow::ToWide(const std::string& s)
{
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 0) return L"";
    std::wstring out(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &out[0], len);
    if (!out.empty() && out.back() == L'\0') out.pop_back();
    return out;
}

std::string KeyWindow::ToUtf8(const std::wstring& ws)
{
    if (ws.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "";
    std::string out(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), -1, &out[0], len, nullptr, nullptr);
    if (!out.empty() && out.back() == '\0') out.pop_back();
    return out;
}

bool KeyWindow::Contains(const std::string& text, const std::string& value)
{
    return text.find(value) != std::string::npos;
}

std::string KeyWindow::GetHWID()
{
    char computerName[256] = {};
    DWORD size = sizeof(computerName);
    GetComputerNameA(computerName, &size);

    char userName[256] = {};
    DWORD userSize = sizeof(userName);
    GetUserNameA(userName, &userSize);

    std::string raw = std::string(computerName) + std::string(userName);

    HCRYPTPROV hProv = 0;
    HCRYPTHASH hHash = 0;
    BYTE hash[32] = {};
    DWORD hashLen = 32;

    if (!CryptAcquireContextA(&hProv, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT))
        return "";

    if (!CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hHash))
    {
        CryptReleaseContext(hProv, 0);
        return "";
    }

    if (!CryptHashData(hHash, reinterpret_cast<const BYTE*>(raw.c_str()), (DWORD)raw.size(), 0))
    {
        CryptDestroyHash(hHash);
        CryptReleaseContext(hProv, 0);
        return "";
    }

    if (!CryptGetHashParam(hHash, HP_HASHVAL, hash, &hashLen, 0))
    {
        CryptDestroyHash(hHash);
        CryptReleaseContext(hProv, 0);
        return "";
    }

    CryptDestroyHash(hHash);
    CryptReleaseContext(hProv, 0);

    char hex[65] = {};
    for (int i = 0; i < 32; i++)
        sprintf_s(hex + (i * 2), 3, "%02x", hash[i]);

    return std::string(hex);
}

std::string KeyWindow::HttpRequest(const std::wstring& method, const std::wstring& path, const std::string& body)
{
    HINTERNET hSession = WinHttpOpen(
        L"SoezAuth/1.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);

    if (!hSession) return "";

    HINTERNET hConnect = WinHttpConnect(hSession, host_.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect)
    {
        WinHttpCloseHandle(hSession);
        return "";
    }

    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect,
        method.c_str(),
        path.c_str(),
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE);

    if (!hRequest)
    {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return "";
    }

    std::wstring apiWide = ToWide(apiKey_);
    std::wstring headers =
        L"apikey: " + apiWide +
        L"\r\nAuthorization: Bearer " + apiWide +
        L"\r\nContent-Type: application/json";

    BOOL ok = WinHttpSendRequest(
        hRequest,
        headers.c_str(),
        (DWORD)-1L,
        body.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)body.c_str(),
        (DWORD)body.size(),
        (DWORD)body.size(),
        0);

    if (ok)
        ok = WinHttpReceiveResponse(hRequest, nullptr);

    std::string result;
    if (ok)
    {
        char buffer[4096];
        DWORD read = 0;

        do
        {
            read = 0;
            if (!WinHttpReadData(hRequest, buffer, sizeof(buffer), &read))
                break;
            if (read > 0)
                result.append(buffer, read);
        } while (read > 0);
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    return result;
}

bool KeyWindow::CheckKeyOnline(const std::string& key)
{
    std::wstring path = L"/rest/v1/keys?key=eq." + ToWide(key);

    std::string response = HttpRequest(L"GET", path);
    if (response.empty()) return false;
    if (response == "[]" || response.find("[]") != std::string::npos) return false;
    if (Contains(response, "\"active\":false")) return false;

    std::string hwid = GetHWID();
    if (hwid.empty()) return false;

    if (Contains(response, "\"hwid\":null") || Contains(response, "\"hwid\":\"\""))
    {
        std::string body = "{\"hwid\":\"" + hwid + "\"}";
        HttpRequest(L"PATCH", path, body);
        return true;
    }

    return Contains(response, hwid);
}

void KeyWindow::OnLogin()
{
    wchar_t buf[128] = {};
    GetWindowTextW(editKey_, buf, 128);

    std::wstring ws(buf);
    std::string key = ToUtf8(ws);

    if (key.empty())
    {
        SetStatusText(L"ENTER A KEY", RGB(255, 60, 60));
        return;
    }

    EnableWindow(btnLogin_, FALSE);
    SetStatusText(L"CHECKING...", RGB(255, 165, 0));

    if (CheckKeyOnline(key))
    {
        authenticated_ = true;
        finished_ = true;
        SetStatusText(L"ACCESS GRANTED", RGB(50, 205, 50));

        DestroyWindow(hwnd_);
        return;
    }
    else
    {
        SetStatusText(L"INVALID KEY", RGB(255, 60, 60));
    }

    EnableWindow(btnLogin_, TRUE);
}

void KeyWindow::DrawGradientButton(LPDRAWITEMSTRUCT dis, COLORREF c1, COLORREF c2, bool hover)
{
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;

    int height = rc.bottom - rc.top;
    for (int y = 0; y < height; y++)
    {
        float t = (height <= 1) ? 0.0f : (float)y / (float)(height - 1);

        BYTE r = (BYTE)((1.0f - t) * GetRValue(c1) + t * GetRValue(c2));
        BYTE g = (BYTE)((1.0f - t) * GetGValue(c1) + t * GetGValue(c2));
        BYTE b = (BYTE)((1.0f - t) * GetBValue(c1) + t * GetBValue(c2));

        HPEN pen = CreatePen(PS_SOLID, 1, RGB(r, g, b));
        HPEN oldPen = (HPEN)SelectObject(hdc, pen);
        MoveToEx(hdc, rc.left, rc.top + y, nullptr);
        LineTo(hdc, rc.right, rc.top + y);
        SelectObject(hdc, oldPen);
        DeleteObject(pen);
    }

    if (hover)
    {
        HPEN glowPen = CreatePen(PS_SOLID, 1, RGB(76, 133, 255));
        HGDIOBJ oldPen = SelectObject(hdc, glowPen);
        HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(HOLLOW_BRUSH));
        Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
        SelectObject(hdc, oldBrush);
        SelectObject(hdc, oldPen);
        DeleteObject(glowPen);
    }

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));
    SelectObject(hdc, fontNormal_);
    DrawTextW(hdc, L"LOGIN", -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void KeyWindow::DrawCloseButton(LPDRAWITEMSTRUCT dis, bool hover)
{
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;

    HBRUSH brush = CreateSolidBrush(hover ? RGB(40, 40, 40) : RGB(21, 21, 21));
    FillRect(hdc, &rc, brush);
    DeleteObject(brush);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));
    SelectObject(hdc, fontNormal_);
    DrawTextW(hdc, L"X", -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void KeyWindow::OnPaint()
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd_, &ps);

    RECT rcClient;
    GetClientRect(hwnd_, &rcClient);

    HBRUSH bg = CreateSolidBrush(RGB(18, 18, 18));
    FillRect(hdc, &rcClient, bg);
    DeleteObject(bg);

    RECT rcTop = { 0, 0, 430, 40 };
    HBRUSH top = CreateSolidBrush(RGB(21, 21, 21));
    FillRect(hdc, &rcTop, top);
    DeleteObject(top);

    HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(42, 42, 42));
    HGDIOBJ oldPen = SelectObject(hdc, borderPen);
    HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(HOLLOW_BRUSH));
    Rectangle(hdc, 0, 0, 429, 269);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(borderPen);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));
    SelectObject(hdc, fontTitle_);

    RECT rcTitle = { 15, 8, 200, 32 };
    DrawTextW(hdc, L"SO EZ LOGIN", -1, &rcTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    SetTextColor(hdc, RGB(154, 154, 154));
    SelectObject(hdc, fontSmall_);

    RECT rcLabel = { 70, 64, 250, 80 };
    DrawTextW(hdc, L"ENTER ACCESS KEY", -1, &rcLabel, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    EndPaint(hwnd_, &ps);
}

LRESULT CALLBACK KeyWindow::StatusProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR refData)
{
    auto* self = reinterpret_cast<KeyWindow*>(refData);

    if (msg == WM_PAINT)
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);

        RECT rc;
        GetClientRect(hwnd, &rc);

        HBRUSH bg = CreateSolidBrush(RGB(18, 18, 18));
        FillRect(hdc, &rc, bg);
        DeleteObject(bg);

        wchar_t text[128] = {};
        GetWindowTextW(hwnd, text, 128);

        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, self->statusColor_);
        SelectObject(hdc, self->fontSmall_);
        DrawTextW(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        EndPaint(hwnd, &ps);
        return 0;
    }

    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK KeyWindow::EditProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR refData)
{
    auto* self = reinterpret_cast<KeyWindow*>(refData);

    if (msg == WM_KEYDOWN && wParam == VK_RETURN)
    {
        self->OnLogin();
        return 0;
    }

    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK KeyWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    KeyWindow* self = nullptr;

    if (msg == WM_NCCREATE)
    {
        CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = reinterpret_cast<KeyWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)self);
        self->hwnd_ = hwnd;
    }
    else
    {
        self = reinterpret_cast<KeyWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (!self)
        return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg)
    {
    case WM_CREATE:
        self->OnCreate();
        return 0;

    case WM_LBUTTONDOWN:
    {
        POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        if (pt.y <= 40)
        {
            self->dragging_ = true;
            SetCapture(hwnd);

            GetCursorPos(&self->dragStartMouse_);
            RECT wr;
            GetWindowRect(hwnd, &wr);
            self->dragStartWindow_.x = wr.left;
            self->dragStartWindow_.y = wr.top;
        }
        return 0;
    }

    case WM_MOUSEMOVE:
        if (self->dragging_)
        {
            POINT cur;
            GetCursorPos(&cur);

            int dx = cur.x - self->dragStartMouse_.x;
            int dy = cur.y - self->dragStartMouse_.y;

            SetWindowPos(hwnd, nullptr,
                self->dragStartWindow_.x + dx,
                self->dragStartWindow_.y + dy,
                0, 0,
                SWP_NOSIZE | SWP_NOZORDER);
        }
        return 0;

    case WM_LBUTTONUP:
        if (self->dragging_)
        {
            self->dragging_ = false;
            ReleaseCapture();
        }
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case ID_BTN_LOGIN:
            self->OnLogin();
            return 0;

        case ID_BTN_CLOSE:
            self->finished_ = true;
            self->authenticated_ = false;
            DestroyWindow(hwnd);
            return 0;
        }
        break;

    case WM_DRAWITEM:
    {
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
        bool hover = (dis->itemState & ODS_HOTLIGHT) != 0 || (dis->itemState & ODS_SELECTED) != 0;

        if (dis->CtlID == ID_BTN_LOGIN)
        {
            self->DrawGradientButton(dis, RGB(45, 108, 255), RGB(30, 78, 216), hover);
            return TRUE;
        }

        if (dis->CtlID == ID_BTN_CLOSE)
        {
            self->DrawCloseButton(dis, hover);
            return TRUE;
        }
        break;
    }

    case WM_CTLCOLORSTATIC:
    {
        HDC hdc = (HDC)wParam;
        HWND ctl = (HWND)lParam;

        if (ctl == self->txtStatus_)
        {
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, self->statusColor_);
            return (LRESULT)GetStockObject(NULL_BRUSH);
        }
        break;
    }

    case WM_CTLCOLOREDIT:
    {
        HDC hdc = (HDC)wParam;
        SetBkColor(hdc, RGB(28, 28, 28));
        SetTextColor(hdc, RGB(255, 255, 255));

        static HBRUSH editBrush = CreateSolidBrush(RGB(28, 28, 28));
        return (LRESULT)editBrush;
    }

    case WM_PAINT:
        self->OnPaint();
        return 0;

    case WM_DESTROY:
        DeleteObject(self->fontTitle_);
        DeleteObject(self->fontNormal_);
        DeleteObject(self->fontSmall_);
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}