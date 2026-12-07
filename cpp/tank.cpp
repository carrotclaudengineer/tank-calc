// Расчёт грузоподъёмности вагона-цистерны
// Просеков Е., Тарасов Н., Бычков Д., ЦВП-141
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cwchar>
#include <string>

using namespace Gdiplus;

#define IDR_SCHEME 101

enum { ID_T = 1001, ID_M0, ID_P0, ID_LC, ID_L, ID_F, ID_R, ID_OIL, ID_LPG, ID_CALC, ID_CLEAR };

// ---------- Оформление ----------
static const Color C_BG      (255, 241, 245, 249);
static const Color C_HEADER  (255,  30,  41,  59);
static const Color C_CARD    (255, 255, 255, 255);
static const Color C_BORDER  (255, 226, 232, 240);
static const Color C_INPUT   (255, 203, 213, 225);
static const Color C_TEXT    (255,  15,  23,  42);
static const Color C_MUTED   (255, 100, 116, 139);
static const Color C_ACCENT  (255,  37,  99, 235);
static const Color C_ACCENT_D(255,  29,  78, 216);
static const Color C_ACCENT_L(255, 219, 234, 254);
static const Color C_ERROR   (255, 220,  38,  38);
static const COLORREF CR_TEXT = RGB(15, 23, 42);

static const int CLIENT_W = 1000, CLIENT_H = 825;
static double g_scale = 1.0;
static int S(double v) { return (int)(v * g_scale + 0.5); }
static REAL F(double v) { return (REAL)(v * g_scale); }

static const wchar_t* FONT_NAME = L"Segoe UI";
static HFONT hEditFont;
static FontFamily* g_family = nullptr;   // Segoe UI, а если его нет — системный шрифт
static Bitmap* g_scheme = nullptr;

// ---------- Поля ввода ----------
struct Field { int id; const wchar_t* label; const wchar_t* sym; int card; int row; HWND hwnd; };
static Field g_fields[] = {
    { ID_T,  L"Масса тары",                 L"T",  0, 0, nullptr },
    { ID_M0, L"Количество осей",            L"m0", 0, 1, nullptr },
    { ID_P0, L"Осевая нагрузка",            L"P0", 0, 2, nullptr },
    { ID_LC, L"Длина по осям сцепления",    L"Lc", 0, 3, nullptr },
    { ID_L,  L"Длина цилиндрической части", L"L",  1, 0, nullptr },
    { ID_F,  L"Высота днища",               L"F",  1, 1, nullptr },
    { ID_R,  L"Радиус котла",               L"R",  1, 2, nullptr },
};
static const int NFIELDS = sizeof(g_fields) / sizeof(g_fields[0]);

static const int CARD_Y = 92, CARD_H = 312;
static const int CARD_X[3] = { 20, 340, 660 };
static const int CARD_W[3] = { 300, 300, 320 };

static int g_cargo = 0;               // 0 – не выбран, 1 – нефть, 2 – СУГ
static std::wstring g_result = L"—", g_volume = L"—", g_qpn = L"—";
static std::wstring g_error;
static HWND g_focused = nullptr;
static HWND hOil, hLpg, hCalc, hClear;

static RECT FieldBox(const Field& f)
{
    int x = CARD_X[f.card] + 20, y = CARD_Y + 74 + f.row * 62;
    return { x, y, x + CARD_W[f.card] - 40, y + 34 };
}

// ---------- Рисование ----------
static void RoundRect(GraphicsPath& p, REAL x, REAL y, REAL w, REAL h, REAL r)
{
    REAL d = r * 2;
    p.AddArc(x, y, d, d, 180, 90);
    p.AddArc(x + w - d, y, d, d, 270, 90);
    p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    p.AddArc(x, y + h - d, d, d, 90, 90);
    p.CloseFigure();
}

static void FillRound(Graphics& g, const Color& fill, const Color* border,
                      double x, double y, double w, double h, double r)
{
    GraphicsPath p;
    RoundRect(p, F(x), F(y), F(w), F(h), F(r));
    SolidBrush b(fill);
    g.FillPath(&b, &p);
    if (border) { Pen pen(*border, F(1)); g.DrawPath(&pen, &p); }
}

static void Text(Graphics& g, const wchar_t* s, double x, double y, double size,
                 int style, const Color& c, double w = 0, StringAlignment align = StringAlignmentNear)
{
    Font font(g_family, F(size), style, UnitPixel);
    SolidBrush b(c);
    StringFormat fmt;
    fmt.SetAlignment(align);
    if (w > 0) {
        RectF r(F(x), F(y), F(w), F(size * 2));
        g.DrawString(s, -1, &font, r, &fmt, &b);
    } else {
        g.DrawString(s, -1, &font, PointF(F(x), F(y)), &fmt, &b);
    }
}

static void PaintWindow(HDC dc)
{
    int W = S(CLIENT_W), H = S(CLIENT_H);
    Bitmap buf(W, H, PixelFormat32bppARGB);
    Graphics g(&buf);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    g.Clear(C_BG);

    // Шапка
    SolidBrush hb(C_HEADER);
    g.FillRectangle(&hb, 0, 0, W, S(72));
    Text(g, L"Расчёт грузоподъёмности вагона-цистерны", 20, 12, 22, FontStyleBold, Color(255, 255, 255, 255));
    Text(g, L"Просеков Е., Тарасов Н., Бычков Д.  ·  группа ЦВП-141", 21, 44, 13, FontStyleRegular, Color(255, 148, 163, 184));

    // Карточки
    const wchar_t* titles[3] = { L"Вагон", L"Котёл", L"Груз" };
    for (int i = 0; i < 3; ++i) {
        FillRound(g, C_CARD, &C_BORDER, CARD_X[i], CARD_Y, CARD_W[i], CARD_H, 10);
        Text(g, titles[i], CARD_X[i] + 20, CARD_Y + 16, 16, FontStyleBold, C_TEXT);
    }

    // Поля ввода: подпись + рамка
    for (const Field& f : g_fields) {
        RECT b = FieldBox(f);
        std::wstring lbl = std::wstring(f.label) + L", " + f.sym;
        Text(g, lbl.c_str(), b.left, b.top - 22, 13, FontStyleRegular, C_MUTED);
        bool focus = (g_focused == f.hwnd);
        const Color& bc = focus ? C_ACCENT : C_INPUT;
        FillRound(g, C_CARD, &bc, b.left, b.top, b.right - b.left, b.bottom - b.top, 6);
        if (focus) {
            GraphicsPath p;
            RoundRect(p, F(b.left - 2), F(b.top - 2), F(b.right - b.left + 4), F(b.bottom - b.top + 4), F(8));
            Pen ring(Color(70, 37, 99, 235), F(2));
            g.DrawPath(&ring, &p);
        }
    }

    // Груз: параметры
    int cx = CARD_X[2] + 20, cw = CARD_W[2] - 40;
    const wchar_t* params = g_cargo == 1 ? L"K = 0.98    ρ = 0.80 т/м³"
                          : g_cargo == 2 ? L"K = 0.85    ρ = 0.51 т/м³"
                                         : L"Выберите тип груза";
    Text(g, params, cx, CARD_Y + 92, 13, FontStyleRegular, C_MUTED);

    // Результат: V, P, q_пн
    FillRound(g, Color(255, 248, 250, 252), &C_BORDER, cx, CARD_Y + 118, cw, 124, 8);
    if (g_error.empty()) {
        const wchar_t* names[3] = { L"Объём котла V, м³", L"Грузоподъёмность P, т", L"Погонная нагрузка qпн, т/м" };
        const std::wstring* vals[3] = { &g_volume, &g_result, &g_qpn };
        for (int i = 0; i < 3; ++i) {
            double y = CARD_Y + 126 + i * 38;
            Text(g, names[i], cx + 12, y + 7, 12, FontStyleRegular, C_MUTED);
            bool empty = (*vals[i] == L"—");
            Text(g, vals[i]->c_str(), cx + 12, y, i == 1 ? 20 : 17, FontStyleBold,
                 empty ? C_MUTED : (i == 1 ? C_ACCENT : C_TEXT), cw - 24, StringAlignmentFar);
        }
    } else {
        Text(g, g_error.c_str(), cx + 12, CARD_Y + 166, 14, FontStyleBold, C_ERROR, cw - 24, StringAlignmentCenter);
    }

    // Схема
    int sy = 414;
    FillRound(g, C_CARD, &C_BORDER, 20, sy, 960, 391, 10);
    Text(g, L"Схема вагона-цистерны", 40, sy + 16, 16, FontStyleBold, C_TEXT);
    if (g_scheme) {
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        double iw = 920, ih = iw * g_scheme->GetHeight() / g_scheme->GetWidth();
        g.DrawImage(g_scheme, F(40), F(sy + 50), F(iw), F(ih));
    }

    Graphics out(dc);
    out.DrawImage(&buf, 0, 0);
}

static void DrawButton(const DRAWITEMSTRUCT* di)
{
    RECT r = di->rcItem;
    int w = r.right - r.left, h = r.bottom - r.top;
    Bitmap buf(w, h, PixelFormat32bppARGB);
    Graphics g(&buf);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    g.Clear(C_CARD);

    bool pressed = di->itemState & ODS_SELECTED;
    bool focus = di->itemState & ODS_FOCUS;
    int id = di->CtlID;
    wchar_t text[64];
    GetWindowTextW(di->hwndItem, text, 64);

    Color fill = C_CARD, border = C_INPUT, fg = C_TEXT;
    if (id == ID_CALC) { fill = pressed ? C_ACCENT_D : C_ACCENT; border = fill; fg = Color(255, 255, 255, 255); }
    else if (id == ID_CLEAR) { fill = pressed ? C_BG : C_CARD; }
    else {
        bool on = (id == ID_OIL && g_cargo == 1) || (id == ID_LPG && g_cargo == 2);
        if (on) { fill = C_ACCENT_L; border = C_ACCENT; fg = C_ACCENT_D; }
        else if (pressed) fill = C_BG;
    }

    GraphicsPath p;
    RoundRect(p, 0.5f, 0.5f, (REAL)w - 1.5f, (REAL)h - 1.5f, F(7));
    SolidBrush b(fill);
    g.FillPath(&b, &p);
    Pen pen(border, F(1));
    g.DrawPath(&pen, &p);
    if (focus && (id == ID_CALC || id == ID_CLEAR)) {
        GraphicsPath fp;
        RoundRect(fp, F(3), F(3), (REAL)w - F(6) - 1, (REAL)h - F(6) - 1, F(5));
        Pen fpen(id == ID_CALC ? Color(120, 255, 255, 255) : Color(120, 37, 99, 235), F(1));
        g.DrawPath(&fpen, &fp);
    }

    Font font(g_family, F(15), FontStyleBold, UnitPixel);
    SolidBrush tb(fg);
    StringFormat fmt;
    fmt.SetAlignment(StringAlignmentCenter);
    fmt.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(text, -1, &font, RectF(0, 0, (REAL)w, (REAL)h), &fmt, &tb);

    Graphics out(di->hDC);
    out.DrawImage(&buf, (INT)r.left, (INT)r.top);
}

// ---------- Логика ----------
static bool ReadNumber(HWND edit, double& value)
{
    wchar_t buf[64];
    GetWindowTextW(edit, buf, 64);
    for (wchar_t* p = buf; *p; ++p) if (*p == L',') *p = L'.';
    wchar_t* end;
    value = wcstod(buf, &end);
    if (end == buf) return false;
    while (*end == L' ') ++end;
    return *end == 0;
}

static void Calculate(HWND wnd)
{
    double v[NFIELDS];
    g_error.clear();
    for (int i = 0; i < NFIELDS; ++i) {
        if (!ReadNumber(g_fields[i].hwnd, v[i])) { g_error = L"Заполните все поля числами"; break; }
        if (v[i] < 0) { g_error = L"Значения не могут быть < 0"; break; }
    }
    if (g_error.empty() && v[3] <= 0) g_error = L"Длина Lc должна быть больше 0";
    if (g_error.empty() && g_cargo == 0) g_error = L"Выберите тип груза";

    if (g_error.empty()) {
        double T = v[0], m0 = v[1], P0 = v[2], Lc = v[3], L = v[4], f = v[5], R = v[6];
        double K  = g_cargo == 1 ? 0.98 : 0.85;
        double ro = g_cargo == 1 ? 0.8  : 0.51;
        double V  = (4.0 / 3.0 * f + L) * 3.14159 * R * R;           // объём котла
        double P1 = V * ro * K;                                      // по объёму котла
        double P2 = m0 * P0 - T;                                     // по нагрузке на оси
        double P  = P1 < P2 ? P1 : P2;
        wchar_t out[64];
        double q  = P / Lc;                                          // погонная нагрузка
        swprintf(out, 64, L"%.3f", V); g_volume = out;
        swprintf(out, 64, L"%.3f", P); g_result = out;
        swprintf(out, 64, L"%.3f", q); g_qpn = out;
    }
    InvalidateRect(wnd, nullptr, FALSE);
}

static void Clear(HWND wnd)
{
    for (Field& f : g_fields) SetWindowTextW(f.hwnd, L"");
    g_result = g_volume = g_qpn = L"—";
    g_error.clear();
    InvalidateRect(wnd, nullptr, FALSE);
    SetFocus(g_fields[0].hwnd);
}

static void SetCargo(HWND wnd, int c)
{
    g_cargo = c;
    g_error.clear();
    InvalidateRect(hOil, nullptr, FALSE);
    InvalidateRect(hLpg, nullptr, FALSE);
    InvalidateRect(wnd, nullptr, FALSE);
}

// ---------- Окно ----------
static HWND Child(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style,
                  int x, int y, int w, int h, int id)
{
    return CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                           S(x), S(y), S(w), S(h), parent, (HMENU)(INT_PTR)id,
                           GetModuleHandleW(nullptr), nullptr);
}

static LRESULT CALLBACK WndProc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        for (Field& f : g_fields) {
            RECT b = FieldBox(f);
            f.hwnd = Child(wnd, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL,
                           b.left + 10, b.top + 7, b.right - b.left - 20, 21, f.id);
            SendMessageW(f.hwnd, WM_SETFONT, (WPARAM)hEditFont, TRUE);
        }
        int cx = CARD_X[2] + 20, half = (CARD_W[2] - 40 - 8) / 2;
        hOil   = Child(wnd, L"BUTTON", L"Нефть", BS_OWNERDRAW | WS_TABSTOP, cx, CARD_Y + 48, half, 36, ID_OIL);
        hLpg   = Child(wnd, L"BUTTON", L"СУГ",   BS_OWNERDRAW | WS_TABSTOP, cx + half + 8, CARD_Y + 48, half, 36, ID_LPG);
        hCalc  = Child(wnd, L"BUTTON", L"Рассчитать", BS_OWNERDRAW | WS_TABSTOP, cx, CARD_Y + 258, 172, 38, ID_CALC);
        hClear = Child(wnd, L"BUTTON", L"Очистить",   BS_OWNERDRAW | WS_TABSTOP, cx + 180, CARD_Y + 258, CARD_W[2] - 40 - 180, 38, ID_CLEAR);
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (id == ID_CALC || id == IDOK) Calculate(wnd);
        else if (id == ID_CLEAR) Clear(wnd);
        else if (id == ID_OIL) SetCargo(wnd, 1);
        else if (id == ID_LPG) SetCargo(wnd, 2);
        else if (code == EN_SETFOCUS)  { g_focused = (HWND)lp; InvalidateRect(wnd, nullptr, FALSE); }
        else if (code == EN_KILLFOCUS) { g_focused = nullptr;  InvalidateRect(wnd, nullptr, FALSE); }
        return 0;
    }
    case WM_DRAWITEM:
        DrawButton((const DRAWITEMSTRUCT*)lp);
        return TRUE;
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp, CR_TEXT);
        SetBkColor((HDC)wp, RGB(255, 255, 255));
        return (LRESULT)GetStockObject(WHITE_BRUSH);
    case WM_LBUTTONDOWN: {
        // клик по рамке поля переводит фокус в само поле
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        for (Field& f : g_fields) {
            RECT b = FieldBox(f);
            RECT sb = { S(b.left), S(b.top), S(b.right), S(b.bottom) };
            if (PtInRect(&sb, pt)) { SetFocus(f.hwnd); break; }
        }
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(wnd, &ps);
        PaintWindow(dc);
        EndPaint(wnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(wnd, msg, wp, lp);
}

static Bitmap* LoadPngResource(int id)
{
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10)); // RT_RCDATA
    if (!r) return nullptr;
    DWORD size = SizeofResource(nullptr, r);
    void* src = LockResource(LoadResource(nullptr, r));
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, size);
    memcpy(GlobalLock(mem), src, size);
    GlobalUnlock(mem);
    IStream* stream = nullptr;
    if (CreateStreamOnHGlobal(mem, TRUE, &stream) != S_OK) return nullptr;
    Bitmap* bmp = Bitmap::FromStream(stream);
    stream->Release();
    return bmp;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show)
{
    GdiplusStartupInput gsi;
    ULONG_PTR token;
    GdiplusStartup(&token, &gsi, nullptr);
    g_scheme = LoadPngResource(IDR_SCHEME);
    g_family = new FontFamily(FONT_NAME);
    if (g_family->GetLastStatus() != Ok) {
        delete g_family;
        g_family = FontFamily::GenericSansSerif()->Clone();
    }

    // Масштаб: по DPI экрана, но так, чтобы окно влезало в рабочую область
    HDC sdc = GetDC(nullptr);
    g_scale = GetDeviceCaps(sdc, LOGPIXELSY) / 96.0;
    ReleaseDC(nullptr, sdc);
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    for (;;) {
        RECT rc = { 0, 0, S(CLIENT_W), S(CLIENT_H) };
        AdjustWindowRect(&rc, style, FALSE);
        if ((rc.bottom - rc.top <= work.bottom - work.top && rc.right - rc.left <= work.right - work.left) || g_scale < 0.6) break;
        g_scale -= 0.05;
    }

    hEditFont = CreateFontW(-S(16), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                            CLEARTYPE_QUALITY, 0, FONT_NAME);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"TankCalc";
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    RegisterClassW(&wc);

    RECT rc = { 0, 0, S(CLIENT_W), S(CLIENT_H) };
    AdjustWindowRect(&rc, style, FALSE);
    int ww = rc.right - rc.left, wh = rc.bottom - rc.top;
    int x = work.left + ((work.right - work.left) - ww) / 2;
    int y = work.top + ((work.bottom - work.top) - wh) / 2;
    if (y < work.top) y = work.top;
    HWND wnd = CreateWindowW(L"TankCalc", L"Расчёт грузоподъёмности цистерны — ЦВП-141", style,
                             x, y, ww, wh, nullptr, nullptr, inst, nullptr);
    ShowWindow(wnd, show);
    SetFocus(g_fields[0].hwnd);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        if (!IsDialogMessageW(wnd, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    delete g_scheme;
    delete g_family;
    GdiplusShutdown(token);
    return 0;
}
