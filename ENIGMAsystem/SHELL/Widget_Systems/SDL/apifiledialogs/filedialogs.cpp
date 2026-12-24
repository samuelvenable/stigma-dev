/*

 MIT License

 Copyright © 2021-2026 Samuel Venable

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.

*/

#if (defined(_WIN32) && defined(_MSC_VER))
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#endif

#include <cctype>
#include <cstdint>
#include <climits>
#include <cstdlib>
#include <sstream>
#include <vector>
#include <map>

#include <imgui/imgui.h>
#include <imgui/imgui_impl_sdl2.h>
#include <imgui/imgui_impl_sdlrenderer2.h>

#include <ImFileDialog/ImFileDialog.h>
#include <ImFileDialog/ImFileDialogMacros.h>

#include <msgbox/imguial_msgbox.h>

#include <apifilesystem/filesystem.hpp>
#include <apifilesystem/ghc/filesystem.hpp>
#include <apifiledialogs/filedialogs.hpp>

#include <SDL_syswm.h>
#include <sys/stat.h>
#if defined(_WIN32)
#include <windows.h>
#if defined(IFD_USE_SYSTEM_THEME)
#include <dwmapi.h>
#endif
#define HOME_PATH "USERPROFILE"
#else
#if (defined(__APPLE__) && defined(__MACH__))
#include <AppKit/AppKit.h>
#elif ((defined(__linux__) && !defined(__ANDROID__)) || (defined(__FreeBSD__) || defined(__DragonFly__) || defined(__NetBSD__) || defined(__OpenBSD__)) || defined(__sun))
#include <X11/Xlib.h>
#if defined(IFD_USE_SYSTEM_THEME)
#include <gio/gio.h>
#include <gtk/gtk.h>
#endif
#endif
#include <unistd.h>
#define HOME_PATH "HOME"
#endif
#define DIGITS_MIN -999999999999999
#define DIGITS_MAX  999999999999999
#if (defined(_WIN32) && defined(_MSC_VER))
#if defined(IFD_USE_SYSTEM_THEME)
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "advapi32.lib")
#endif
#pragma comment(lib, "SDL2.lib")
#endif
#if defined(_WIN32)
#if defined(IFD_USE_SYSTEM_THEME)
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#endif
#endif

using std::string;
using std::wstring;
using std::vector;

SDL_Window *dialog = nullptr;

namespace {

  #if defined(IFD_USE_SYSTEM_THEME)
  typedef struct {
    float red;
    float green;
    float blue;
  } RGBValues;

  uint32_t NormalizedRGBTo24BitRGB(const float r, const float g, const float b) {
    uint8_t R = (uint8_t)(r * 255.0f);
    uint8_t G = (uint8_t)(g * 255.0f);
    uint8_t B = (uint8_t)(b * 255.0f);
    return ((uint32_t)(B << 16) | (uint32_t)(G << 8)  | (uint32_t)R);
  }
  #endif

  void message_pump() {
    #if defined(_WIN32)
    MSG msg; while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
      TranslateMessage(&msg);
      DispatchMessage(&msg);
    }
    #endif
  }
  
  #if defined(_WIN32) 
  WNDPROC OriginalWndProc = nullptr;
  LRESULT CALLBACK CustomWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_NCLBUTTONDOWN:
      if (wParam == HTCAPTION) {
        return 0;
      }
      break;
    case WM_SYSCOMMAND:
      if ((wParam & 0xFFF0) == SC_MOVE) {
        return 0;
      }
      if ((wParam & 0xFFF0) == SC_CLOSE) {
        return 0;
      }
      break;
    case WM_CLOSE:
      return 0;
      break;
    }
    return CallWindowProc(OriginalWndProc, hwnd, msg, wParam, lParam);
  }

  wstring widen(string str) {
    if (str.empty()) return L"";
    size_t wchar_count = str.size() + 1;
    vector<wchar_t> buf(wchar_count);
    wchar_count = (size_t)MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, buf.data(), (int)wchar_count);
    if (!wchar_count) return L"";
    return wstring { buf.data(), wchar_count };
  }

  string narrow(wstring wstr) {
    if (wstr.empty()) return "";
    int nbytes = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.length(), nullptr, 0, nullptr, nullptr);
    if (!nbytes) return "";
    vector<char> buf((size_t)nbytes);
    nbytes = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.length(), buf.data(), nbytes, nullptr, nullptr);
    if (!nbytes) return "";
    return string { buf.data(), (size_t)nbytes };
  }

  HICON GetIcon(HWND hWnd) {
    HICON icon = (HICON)SendMessageW(hWnd, WM_GETICON, ICON_SMALL, 0);
    if (icon == nullptr)
      icon = (HICON)GetClassLongPtrW(hWnd, GCLP_HICONSM);
    if (icon == nullptr)
      icon = LoadIconW((HINSTANCE)GetWindowLongPtrW(hWnd, GWLP_HINSTANCE), MAKEINTRESOURCEW(0));
    if (icon == nullptr)
      icon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    return icon;
  }

  #if defined(IFD_USE_SYSTEM_THEME)
  BOOL isLightTheme() {
    DWORD value = 1;
    DWORD dataSize = sizeof(value);
    LSTATUS status = RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &value, &dataSize);
    BOOL result = ((status == ERROR_SUCCESS) ? (value == 1) : TRUE);
    return result;
  }

  void SwitchToDarkThemeRelativeToCurrentTheme(HWND hWnd) {
    BOOL isDarkTheme = !isLightTheme();
    DwmSetWindowAttribute(hWnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &isDarkTheme, sizeof(isDarkTheme));
  }

  RGBValues GetWindowColor() {
    RGBValues result = { 0.0, 0.0, 0.0 };
    if (isLightTheme()) {
      result.red = (float)(243.0 / 255.0);
      result.green = (float)(243.0 / 255.0);
      result.blue = (float)(243.0 / 255.0);
      return result;
    }
    result.red = (float)(32.0 / 255.0);
    result.green = (float)(32.0 / 255.0);
    result.blue = (float)(32.0 / 255.0);
    return result;
  }

  RGBValues GetTextColor() {
    RGBValues result = { 0.0, 0.0, 0.0 };
    if (isLightTheme()) {
      result.red = (float)(0.0 / 255.0);
      result.green = (float)(0.0 / 255.0);
      result.blue = (float)(0.0 / 255.0);
      return result;
    }
    result.red = (float)(255.0 / 255.0);
    result.green = (float)(255.0 / 255.0);
    result.blue = (float)(255.0 / 255.0);
    return result;
  }

  RGBValues GetAccentColor() {
    DWORD rgbColor = 0;
    BOOL opaque = FALSE;
    RGBValues result = { 0.0, 0.0, 0.0 };
    if (SUCCEEDED(DwmGetColorizationColor(&rgbColor, &opaque))) {
      result.red = (float)(((rgbColor >> 16) & 0xFF) / 255.0);
      result.green = (float)(((rgbColor >> 8) & 0xFF) / 255.0);
      result.blue = (float)((rgbColor & 0xFF) / 255.0);
      return result;
    }
    result.red = (float)(0.0 / 255.0);
    result.green = (float)(120.0 / 255.0);
    result.blue = (float)(215.0 / 255.0);
    return result; 
  }
  #endif
  #elif ((defined(__APPLE__) && defined(__MACH__)) && defined(IFD_USE_SYSTEM_THEME))
  RGBValues GetWindowColor() {
    @autoreleasepool {
      [NSApplication sharedApplication];
      __block RGBValues result = { 0.0, 0.0, 0.0 };
      __block CGFloat red = 0.0, green = 0.0, blue = 0.0, alpha = 1.0;
      [NSApp.effectiveAppearance performAsCurrentDrawingAppearance:^{
        NSColor *windowColor = [NSColor windowBackgroundColor];
        NSColor *rgbColor = [windowColor colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];  
        if (rgbColor) {
          [rgbColor getRed:&red green:&green blue:&blue alpha:&alpha];
        }
      }];
      result.red = (float)red;
      result.green = (float)green;
      result.blue = (float)blue;
      return result;
    }
  }

  RGBValues GetTextColor() {
    @autoreleasepool {
      [NSApplication sharedApplication];
      __block RGBValues result = { 0.0, 0.0, 0.0 };
      __block CGFloat red = 0.0, green = 0.0, blue = 0.0, alpha = 1.0;
      [NSApp.effectiveAppearance performAsCurrentDrawingAppearance:^{
        NSColor *textColor = [NSColor labelColor];
        NSColor *rgbColor = [textColor colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
        if (rgbColor) {
          [rgbColor getRed:&red green:&green blue:&blue alpha:&alpha];
        }
      }];
      result.red = (float)red;
      result.green = (float)green;
      result.blue = (float)blue;
      return result;
    }
  }

  RGBValues GetAccentColor() {
    @autoreleasepool {
      [NSApplication sharedApplication];
      __block RGBValues result = { 0.0, 0.0, 0.0 };
      __block CGFloat red = 0.0, green = 0.0, blue = 0.0, alpha = 1.0;
      [NSApp.effectiveAppearance performAsCurrentDrawingAppearance:^{
        NSColor *accentColor = [NSColor controlAccentColor];
        NSColor *rgbColor = [accentColor colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
        if (rgbColor) {
          [rgbColor getRed:&red green:&green blue:&blue alpha:&alpha];
        }
      }];
      result.red = (float)red;
      result.green = (float)green;
      result.blue = (float)blue;
      return result;
    }
  }
  #elif (((defined(__linux__) && !defined(__ANDROID__)) || (defined(__FreeBSD__) || defined(__DragonFly__) || defined(__NetBSD__) || defined(__OpenBSD__)) || defined(__sun)) && defined(IFD_USE_SYSTEM_THEME))
  bool gtkinit = false;
  bool isDarkTheme() {
    if (!gtkinit) {
      gtk_init(nullptr, nullptr);
      setlocale(LC_NUMERIC, "C");
    }
    gtkinit = true;
    GtkSettings *settings = gtk_settings_get_default();
    if (!settings) {
      return false;
    }
    gboolean prefer_dark = FALSE;
    gchar *theme_name = nullptr;
    g_object_get(settings, "gtk-application-prefer-dark-theme", &prefer_dark, "gtk-theme-name", &theme_name, nullptr);
    bool is_dark = (prefer_dark == TRUE);
    if (!is_dark && theme_name != nullptr) {
      std::string theme(theme_name);
      if (theme.size() >= 5 && theme.compare(theme.size() - 5, 5, "-dark") == 0) {
        is_dark = true;
      }
    }
    g_free(theme_name);
    return is_dark;
  }

  RGBValues GetWindowColor() {
    bool isLightTheme = !isDarkTheme();
    RGBValues result = { 0.0, 0.0, 0.0 };
    GdkRGBA rgbColor = { 0.0, 0.0, 0.0, 1.0 };
    if (isLightTheme) gdk_rgba_parse(&rgbColor, "#fafafb");
    else gdk_rgba_parse(&rgbColor, "#222226");
    result.red = (float)rgbColor.red;
    result.green = (float)rgbColor.green;
    result.blue = (float)rgbColor.blue;
    return result;
  }

  RGBValues GetTextColor() {
    bool isLightTheme = !isDarkTheme();
    RGBValues result = { 0.0, 0.0, 0.0 };
    GdkRGBA rgbColor = { 0.0, 0.0, 0.0, 1.0 };
    if (isLightTheme) gdk_rgba_parse(&rgbColor, "#000006cc");
    else gdk_rgba_parse(&rgbColor, "#ffffff");
    result.red = (float)rgbColor.red;
    result.green = (float)rgbColor.green;
    result.blue = (float)rgbColor.blue;
    return result;
  }

  RGBValues GetAccentColor() {
    if (!gtkinit) {
      gtk_init(nullptr, nullptr);
      setlocale(LC_NUMERIC, "C");
    }
    gtkinit = true;
    RGBValues result = { 0.0, 0.0, 0.0 };
    GdkRGBA rgbColor = { 0.0, 0.0, 0.0, 1.0 };
    GtkStyleContext *ctx = gtk_style_context_new();
    GtkWidgetPath *path = gtk_widget_path_new();
    gtk_widget_path_append_type(path, GTK_TYPE_WINDOW);
    gtk_style_context_set_path(ctx, path);
    const char *colorNames[] = {
      "accent_bg_color",
      "accent_color",
      "theme_selected_bg_color"
    };
    gboolean exists = FALSE;
    for (size_t i = 0; i < G_N_ELEMENTS(colorNames); i++) {
      if (gtk_style_context_lookup_color(ctx, colorNames[i], &rgbColor)) {
        exists = TRUE;
        break;
      }
    }
    gtk_widget_path_unref(path);
    g_object_unref(ctx);
    if (!exists) {
      gdk_rgba_parse(&rgbColor, "#3584e4");
    }
    result.red = (float)rgbColor.red;
    result.green = (float)rgbColor.green;
    result.blue = (float)rgbColor.blue;
    return result;
  }
  #else
  RGBValues GetWindowColor() {
    RGBValues result = { 0.0, 0.0, 0.0 };
    result.red = (float)(243.0 / 255.0);
    result.green = (float)(243.0 / 255.0);
    result.blue = (float)(243.0 / 255.0);
    return result;
  }

  RGBValues GetTextColor() {
    RGBValues result = { 0.0, 0.0, 0.0 };
    result.red = (float)(0.0 / 255.0);
    result.green = (float)(0.0 / 255.0);
    result.blue = (float)(0.0 / 255.0);
    return result;
  }

  RGBValues GetAccentColor() {
    RGBValues result = { 0.0, 0.0, 0.0 };
    result.red = (float)(0.0 / 255.0);
    result.green = (float)(120.0 / 255.0);
    result.blue = (float)(215.0 / 255.0);
    return result; 
  }
  #endif

  string string_replace_all(string str, string substr, string nstr) {
    size_t pos = 0;
    while ((pos = str.find(substr, pos)) != string::npos) {
      message_pump();
      str.replace(pos, substr.length(), nstr);
      pos += nstr.length();
    }
    return str;
  }

  vector<string> string_split(string str, char delimiter) {
    vector<string> vec;
    std::stringstream sstr(str); string tmp;
    while (std::getline(sstr, tmp, delimiter)) {
       message_pump(); vec.push_back(tmp);
    }
    return vec;
  }

  string imgui_filter(string input, bool is_folder) {
    input = string_replace_all(input, "\r", "");
    input = string_replace_all(input, "\n", "");
    input = string_replace_all(input, "{", "");
    input = string_replace_all(input, "}", "");
    input = string_replace_all(input, ",", "");
    vector<string> stringVec = string_split(input, '|');
    string string_output;
    unsigned index = 0;
    for (string str : stringVec) {
      message_pump();
      if (index % 2 == 0)
        string_output += str + string("{");
      else {
        std::replace(str.begin(), str.end(), ';', ',');
        string_output += string_replace_all(str, "*.", ".") + string("},");
      }
      index += 1;
    }
    if (!is_folder) {
      string_output += ".*";
    }
    return string_output;
  }

  enum {
    openFile,
    openFiles,
    saveFile,
    selectFolder,
    oneButton,
    twoButtons,
    threeButtons,
    stringInputBox,
    numberInputBox,
    colorPicker
  };

  string expand_without_trailing_slash(string dname) {
    std::error_code ec;
    dname = ngs::fs::environment_expand_variables(dname);
    ghc::filesystem::path p = ghc::filesystem::path(dname);
    p = ghc::filesystem::absolute(p, ec);
    if (ec.value() != 0) return "";
    dname = p.string();
    #if defined(_WIN32)
    while ((dname.back() == '\\' || dname.back() == '/') &&
      (p.root_name().string() + "\\" != dname && p.root_name().string() + "/" != dname)) {
      message_pump();
      p = ghc::filesystem::path(dname); dname.pop_back();
    }
    #else
    while (dname.back() == '/' && (!dname.empty() && dname[0] != '/' && dname.length() != 1)) {
      dname.pop_back();
    }
    #endif
    return dname;
  }

  string remove_trailing_zeros(double numb) {
    string strnumb = std::to_string(numb);
    while (!strnumb.empty() && strnumb.find('.') != string::npos && (strnumb.back() == '.' || strnumb.back() == '0'))
      strnumb.pop_back();
    return strnumb;
  }

  struct ImVec3 { float x, y, z; ImVec3(float _x = 0.0f, float _y = 0.0f, float _z = 0.0f) { x = _x; y = _y; z = _z; } };

  void imgui_easy_theming(ImVec3 color_for_text, ImVec3 color_for_head, ImVec3 color_for_area, ImVec3 color_for_body, ImVec3 color_for_pops) {
    ImGuiStyle &style = ImGui::GetStyle();
    style.Colors[ImGuiCol_Text] = ImVec4(color_for_text.x, color_for_text.y, color_for_text.z, 1.00f);
    style.Colors[ImGuiCol_InputTextCursor] = ImVec4(color_for_text.x, color_for_text.y, color_for_text.z, 1.00f);
    style.Colors[ImGuiCol_TextDisabled] = ImVec4(color_for_text.x, color_for_text.y, color_for_text.z, 0.58f);
    style.Colors[ImGuiCol_WindowBg] = ImVec4(color_for_body.x, color_for_body.y, color_for_body.z, 0.95f);
    style.Colors[ImGuiCol_Border] = ImVec4(color_for_body.x, color_for_body.y, color_for_body.z, 0.00f);
    style.Colors[ImGuiCol_BorderShadow] = ImVec4(color_for_body.x, color_for_body.y, color_for_body.z, 0.00f);
    style.Colors[ImGuiCol_TitleBg] = ImVec4(color_for_body.x, color_for_body.y, color_for_body.z, 1.00f);
    style.Colors[ImGuiCol_TitleBgCollapsed] = ImVec4(color_for_body.x, color_for_body.y, color_for_body.z, 0.75f);
    style.Colors[ImGuiCol_TitleBgActive] = ImVec4(color_for_body.x, color_for_body.y, color_for_body.z, 1.00f);
    style.Colors[ImGuiCol_MenuBarBg] = ImVec4(color_for_area.x, color_for_area.y, color_for_area.z, 0.47f);
    style.Colors[ImGuiCol_ScrollbarBg] = ImVec4(color_for_body.x, color_for_body.y, color_for_body.z, 1.00f);
    style.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 0.21f);
    style.Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 0.78f);
    style.Colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 1.00f);
    style.Colors[ImGuiCol_CheckMark] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 0.80f);
    style.Colors[ImGuiCol_SliderGrab] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 0.50f);
    style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 1.00f);
    style.Colors[ImGuiCol_TableHeaderBg] = ImVec4(color_for_body.x, color_for_body.y, color_for_body.z, 1.0f);
    style.Colors[ImGuiCol_Header] = ImVec4(color_for_body.x, color_for_body.y, color_for_body.z, 0.76f);
    style.Colors[ImGuiCol_HeaderHovered] = ImVec4(color_for_body.x, color_for_body.y, color_for_body.z, 0.86f);
    style.Colors[ImGuiCol_HeaderActive] = ImVec4(color_for_body.x, color_for_body.y, color_for_body.z, 1.00f);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(color_for_body.x, color_for_body.y, color_for_body.z, 1.00f);
    style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(color_for_body.x, color_for_body.y, color_for_body.z, 0.78f);
    style.Colors[ImGuiCol_FrameBgActive] = ImVec4(color_for_body.x, color_for_body.y, color_for_body.z, 1.00f);
    style.Colors[ImGuiCol_Button] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 0.50f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 0.86f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 1.00f);
    style.Colors[ImGuiCol_ResizeGrip] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 0.15f);
    style.Colors[ImGuiCol_ResizeGripHovered] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 0.78f);
    style.Colors[ImGuiCol_ResizeGripActive] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 1.00f);
    style.Colors[ImGuiCol_PlotLines] = ImVec4(color_for_text.x, color_for_text.y, color_for_text.z, 0.63f);
    style.Colors[ImGuiCol_PlotLinesHovered] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 1.00f);
    style.Colors[ImGuiCol_PlotHistogram] = ImVec4(color_for_text.x, color_for_text.y, color_for_text.z, 0.63f);
    style.Colors[ImGuiCol_PlotHistogramHovered] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 1.00f);
    style.Colors[ImGuiCol_TextSelectedBg] = ImVec4(color_for_head.x, color_for_head.y, color_for_head.z, 0.43f);
    style.Colors[ImGuiCol_PopupBg] = ImVec4(color_for_pops.x, color_for_pops.y, color_for_pops.z, 0.92f);
  }

  void SetupImGuiStyle2() {
    #if defined(IFD_USE_SYSTEM_THEME)
    RGBValues tc = GetTextColor();
    RGBValues ac = GetAccentColor();
    RGBValues wc = GetWindowColor();
    ngs::fs::environment_set_variable("IMGUI_TEXT_COLOR_0", std::to_string(tc.red));
    ngs::fs::environment_set_variable("IMGUI_TEXT_COLOR_1", std::to_string(tc.green));
    ngs::fs::environment_set_variable("IMGUI_TEXT_COLOR_2", std::to_string(tc.blue));
    ngs::fs::environment_set_variable("IMGUI_HEAD_COLOR_0", std::to_string(ac.red));
    ngs::fs::environment_set_variable("IMGUI_HEAD_COLOR_1", std::to_string(ac.green));
    ngs::fs::environment_set_variable("IMGUI_HEAD_COLOR_2", std::to_string(ac.blue));
    ngs::fs::environment_set_variable("IMGUI_AREA_COLOR_0", std::to_string(ac.red));
    ngs::fs::environment_set_variable("IMGUI_AREA_COLOR_1", std::to_string(ac.green));
    ngs::fs::environment_set_variable("IMGUI_AREA_COLOR_2", std::to_string(ac.blue));
    ngs::fs::environment_set_variable("IMGUI_BODY_COLOR_0", std::to_string(wc.red));
    ngs::fs::environment_set_variable("IMGUI_BODY_COLOR_1", std::to_string(wc.green));
    ngs::fs::environment_set_variable("IMGUI_BODY_COLOR_2", std::to_string(wc.blue));
    ngs::fs::environment_set_variable("IMGUI_POPS_COLOR_0", std::to_string(wc.red));
    ngs::fs::environment_set_variable("IMGUI_POPS_COLOR_1", std::to_string(wc.green));
    ngs::fs::environment_set_variable("IMGUI_POPS_COLOR_2", std::to_string(wc.blue));
    #endif
    float text_0 = strtof(ngs::fs::environment_get_variable("IMGUI_TEXT_COLOR_0").c_str(), nullptr);
    float text_1 = strtof(ngs::fs::environment_get_variable("IMGUI_TEXT_COLOR_1").c_str(), nullptr);
    float text_2 = strtof(ngs::fs::environment_get_variable("IMGUI_TEXT_COLOR_2").c_str(), nullptr);
    float head_0 = strtof(ngs::fs::environment_get_variable("IMGUI_HEAD_COLOR_0").c_str(), nullptr);
    float head_1 = strtof(ngs::fs::environment_get_variable("IMGUI_HEAD_COLOR_1").c_str(), nullptr);
    float head_2 = strtof(ngs::fs::environment_get_variable("IMGUI_HEAD_COLOR_2").c_str(), nullptr);
    float area_0 = strtof(ngs::fs::environment_get_variable("IMGUI_AREA_COLOR_0").c_str(), nullptr);
    float area_1 = strtof(ngs::fs::environment_get_variable("IMGUI_AREA_COLOR_1").c_str(), nullptr);
    float area_2 = strtof(ngs::fs::environment_get_variable("IMGUI_AREA_COLOR_2").c_str(), nullptr);
    float body_0 = strtof(ngs::fs::environment_get_variable("IMGUI_BODY_COLOR_0").c_str(), nullptr);
    float body_1 = strtof(ngs::fs::environment_get_variable("IMGUI_BODY_COLOR_1").c_str(), nullptr);
    float body_2 = strtof(ngs::fs::environment_get_variable("IMGUI_BODY_COLOR_2").c_str(), nullptr);
    float pops_0 = strtof(ngs::fs::environment_get_variable("IMGUI_POPS_COLOR_0").c_str(), nullptr);
    float pops_1 = strtof(ngs::fs::environment_get_variable("IMGUI_POPS_COLOR_1").c_str(), nullptr);
    float pops_2 = strtof(ngs::fs::environment_get_variable("IMGUI_POPS_COLOR_2").c_str(), nullptr);
    static ImVec3 color_for_text = ImVec3(text_0, text_1, text_2);
    static ImVec3 color_for_head = ImVec3(head_0, head_1, head_2);
    static ImVec3 color_for_area = ImVec3(area_0, area_1, area_2);
    static ImVec3 color_for_body = ImVec3(body_0, body_1, body_2);
    static ImVec3 color_for_pops = ImVec3(pops_0, pops_1, pops_2);
    imgui_easy_theming(color_for_text, color_for_head, color_for_area, color_for_body, color_for_pops);
  }

  vector<string> fonts;
  SDL_Renderer *renderer = nullptr;
  SDL_Surface *surf = nullptr;
  ImFontAtlas *shared_font_atlas = nullptr;

  string file_dialog_helper(string filter, string fname, string dir, string title, int type, string message = "", string def = "", int defcol = 255) {
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_NOBORDER").empty()) {
      ngs::fs::environment_set_variable("IMGUI_DIALOG_NOBORDER", std::to_string(0));
    }
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_FULLSCREEN").empty()) {
      ngs::fs::environment_set_variable("IMGUI_DIALOG_FULLSCREEN", std::to_string(0));
    }
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_COLORWHEEL").empty()) {
      ngs::fs::environment_set_variable("IMGUI_DIALOG_COLORWHEEL", std::to_string(0));
    }
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_CANCELABLE").empty()) {
      ngs::fs::environment_set_variable("IMGUI_DIALOG_CANCELABLE", std::to_string(0));
    }
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_PASSWORD").empty()) {
      ngs::fs::environment_set_variable("IMGUI_DIALOG_PASSWORD", std::to_string(0));
    }
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_EMBEDDED").empty()) {
      ngs::fs::environment_set_variable("IMGUI_DIALOG_EMBEDDED", std::to_string(0));
    }
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_NOBORDER") != std::to_string(0)) {
      ngs::fs::environment_set_variable("IMGUI_DIALOG_NOBORDER", std::to_string(1));
    }
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_FULLSCREEN") != std::to_string(0)) {
      ngs::fs::environment_set_variable("IMGUI_DIALOG_FULLSCREEN", std::to_string(1));
    }
    ImGuiColorEditFlags pikcer_flag = 0;
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_COLORWHEEL") != std::to_string(0)) {
      ngs::fs::environment_set_variable("IMGUI_DIALOG_COLORWHEEL", std::to_string(1));
      pikcer_flag = ImGuiColorEditFlags_PickerHueWheel;
    }
    #if defined(_WIN32)
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").empty() ||
      ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT") == std::to_string(0) ||
      !IsWindow((HWND)(void *)(std::uintptr_t)strtoull(ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10))) {
      if (ngs::fs::environment_get_variable_exists("IMGUI_DIALOG_PARENT")) ngs::fs::environment_unset_variable("IMGUI_DIALOG_PARENT");
      ngs::fs::environment_set_variable("IMGUI_DIALOG_EMBEDDED", std::to_string(0));
    }
    #else
    if ((ngs::fs::environment_get_variable("IMGUI_DIALOG_FULLSCREEN") == std::to_string(1) ||
      ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").empty() ||
      ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT") == std::to_string(0)) &&
      ngs::fs::environment_get_variable_exists("IMGUI_DIALOG_PARENT")) {
      ngs::fs::environment_unset_variable("IMGUI_DIALOG_PARENT");
    }
    #endif
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_EMBEDDED") != std::to_string(0)) {
      ngs::fs::environment_set_variable("IMGUI_DIALOG_EMBEDDED", std::to_string(1));
    }
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_CANCELABLE") != std::to_string(0)) {
      ngs::fs::environment_set_variable("IMGUI_DIALOG_CANCELABLE", std::to_string(1));
    }
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_PASSWORD") != std::to_string(0)) {
      ngs::fs::environment_set_variable("IMGUI_DIALOG_PASSWORD", std::to_string(1));
    }
    #if defined(SDL_VIDEO_DRIVER_X11)
    ngs::fs::environment_set_variable("SDL_VIDEODRIVER", "x11");
    #endif
    SDL_Window *window = nullptr;
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER);
    SDL_SetHint(SDL_HINT_VIDEO_HIGHDPI_DISABLED, "1");
    SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "2");
    SDL_WindowFlags windowFlags = (SDL_WindowFlags)(
    ((ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").empty()) ? SDL_WINDOW_ALWAYS_ON_TOP : 0) |
    ((ngs::fs::environment_get_variable("IMGUI_DIALOG_NOBORDER") == std::to_string(1)) ? SDL_WINDOW_BORDERLESS : 0) |
    ((ngs::fs::environment_get_variable("IMGUI_DIALOG_FULLSCREEN") == std::to_string(1)) ? 0 : 
    SDL_WINDOW_SKIP_TASKBAR) | SDL_WINDOW_HIDDEN);
    window = SDL_CreateWindow(title.c_str(),
    SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, IFD_DIALOG_WIDTH, IFD_DIALOG_HEIGHT, windowFlags);
    if (window == nullptr) return "";
    dialog = window;
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_FULLSCREEN") == std::to_string(1))
    SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_ACCELERATED);
    if (renderer == nullptr) return "";
    SDL_RendererInfo rendererInfo;
    int rendererInfoError = SDL_GetRendererInfo(renderer, &rendererInfo);
    if (!rendererInfoError) {
       const char *rendererName = rendererInfo.name;
       if (rendererName) {
         //printf("Renderer: %s\n", rendererName);
       }
    }
    static string ini;
    IMGUI_CHECKVERSION();
    if (!shared_font_atlas)
      shared_font_atlas = new ImFontAtlas();
    ImGui::CreateContext(shared_font_atlas);
    ImGuiIO &io = ImGui::GetIO(); (void)io;
    #if defined(_WIN32)
    if (ngs::fs::environment_get_variable("IMGUI_CONFIG_HOME").empty())
      ngs::fs::environment_set_variable("IMGUI_CONFIG_HOME", ngs::fs::environment_get_variable("USERPROFILE"));
    #else
    if (ngs::fs::environment_get_variable("IMGUI_CONFIG_HOME").empty())
      ngs::fs::environment_set_variable("IMGUI_CONFIG_HOME", ngs::fs::environment_get_variable("HOME"));
    #endif
    if (ngs::fs::environment_get_variable("IMGUI_CONFIG_FOLDER").empty())
      ngs::fs::environment_set_variable("IMGUI_CONFIG_FOLDER", "filedialogs");
    if (ngs::fs::environment_get_variable("IMGUI_CONFIG_FAVS").empty())
      ngs::fs::environment_set_variable("IMGUI_CONFIG_FAVS", "filedialogs-favs.txt");
    if (ngs::fs::environment_get_variable("IMGUI_CONFIG_INI").empty())
      ngs::fs::environment_set_variable("IMGUI_CONFIG_INI", "filedialogs-conf.ini");
    #if defined(_WIN32)
    string config_path = ngs::fs::environment_expand_variables("${IMGUI_CONFIG_HOME}\\.config\\${IMGUI_CONFIG_FOLDER}");
    if (!config_path.empty()) {
      if (!ngs::fs::directory_exists(config_path)) ngs::fs::directory_create(config_path);
      ini = ngs::fs::environment_expand_variables(config_path + "\\${IMGUI_CONFIG_INI}");
      int attr = GetFileAttributesW(ghc::filesystem::path(config_path).wstring().c_str());
      if ((attr & FILE_ATTRIBUTE_HIDDEN) == 0) SetFileAttributesW(ghc::filesystem::path(config_path).wstring().c_str(), attr | FILE_ATTRIBUTE_HIDDEN);
    }
    #else
    string config_path = ngs::fs::environment_expand_variables("${IMGUI_CONFIG_HOME}/.config/${IMGUI_CONFIG_FOLDER}");
    if (!config_path.empty()) {
      if (!ngs::fs::directory_exists(config_path)) ngs::fs::directory_create(config_path);
      ini = ngs::fs::environment_expand_variables(config_path + "/${IMGUI_CONFIG_INI}");
    }
    #endif
    io.IniFilename = ((!ini.empty()) ? ini.c_str() : nullptr);
    if (ngs::fs::environment_get_variable("IMGUI_FONT_LOADED") != std::to_string(1)) {
      ngs::im::ifd_load_fonts();
      if (ngs::fs::environment_get_variable("IMGUI_FONT_SIZE").empty())
      ngs::fs::environment_set_variable("IMGUI_FONT_SIZE", std::to_string(20));
      ImFontConfig config;
      config.MergeMode = true; ImFont *font = nullptr; ImWchar ranges[] = { 0x0020, 0xFFFF, 0 };
      float fontSize = strtof(ngs::fs::environment_get_variable("IMGUI_FONT_SIZE").c_str(), nullptr);
      for (unsigned i = 0; i < fonts.size(); i++) {
        message_pump();
        if (ngs::fs::file_exists(fonts[i])) {
          io.Fonts->AddFontFromFileTTF(fonts[i].c_str(), fontSize, (!i) ? nullptr : &config, ranges);
        }
      }
      if (!io.Fonts->Fonts.empty()) io.Fonts->Build();
      ngs::fs::environment_set_variable("IMGUI_FONT_LOADED", std::to_string(1));
    }
    if (ngs::fs::environment_get_variable("IMGUI_DIALOG_THEME").empty()) {
      ngs::fs::environment_set_variable("IMGUI_DIALOG_THEME", std::to_string(-2));
    }
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowBorderSize = 0.0;
    style.WindowPadding = ImVec2(15, 15);
    style.WindowRounding = 0.0f;
    style.FramePadding = ImVec2(5, 5);
    style.FrameRounding = 4.0f;
    style.ItemSpacing = ImVec2(12, 8);
    style.ItemInnerSpacing = ImVec2(8, 6);
    style.IndentSpacing = 25.0f;
    style.ScrollbarSize = 15.0f;
    style.ScrollbarRounding = 9.0f;
    style.GrabMinSize = 5.0f;
    style.GrabRounding = 3.0f;
    style.Colors[ImGuiCol_WindowBg].w = 1.0f;
    style.Colors[ImGuiCol_WindowBg] = ImVec4{ 0.1f, 0.105f, 0.11f, 1.0f };
    style.Colors[ImGuiCol_Header] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };
    style.Colors[ImGuiCol_HeaderHovered] = ImVec4{ 0.3f, 0.305f, 0.31f, 1.0f };
    style.Colors[ImGuiCol_HeaderActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
    style.Colors[ImGuiCol_Button] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4{ 0.3f, 0.305f, 0.31f, 1.0f };
    style.Colors[ImGuiCol_ButtonActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
    style.Colors[ImGuiCol_FrameBg] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };
    style.Colors[ImGuiCol_FrameBgHovered] = ImVec4{ 0.3f, 0.305f, 0.31f, 1.0f };
    style.Colors[ImGuiCol_FrameBgActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
    style.Colors[ImGuiCol_Tab] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
    style.Colors[ImGuiCol_TabHovered] = ImVec4{ 0.38f, 0.3805f, 0.381f, 1.0f };
    style.Colors[ImGuiCol_TabActive] = ImVec4{ 0.28f, 0.2805f, 0.281f, 1.0f };
    style.Colors[ImGuiCol_TabUnfocused] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
    style.Colors[ImGuiCol_TabUnfocusedActive] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };
    style.Colors[ImGuiCol_TitleBg] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
    style.Colors[ImGuiCol_TitleBgActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
    style.Colors[ImGuiCol_TitleBgCollapsed] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
    int theme = (int)strtoul(ngs::fs::environment_get_variable("IMGUI_DIALOG_THEME").c_str(), nullptr, 10);
    #if defined(IFD_USE_SYSTEM_THEME)
    theme = 2;
    #endif
    if (theme == -1) {
      ImGui::StyleColorsClassic();
    } else if (theme == 0) {
      ImGui::StyleColorsDark();
    } else if (theme == 1) {
      ImGui::StyleColorsLight();
    } else if (theme == 2) {
      SetupImGuiStyle2();
    }
    ImGui_ImplSDL2_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer2_Init(renderer);
    ifd::FileDialog::Instance().CreateTexture = [](uint8_t *data, int w, int h, char fmt) -> void * {
      if (surf) SDL_FreeSurface(surf);
      surf = SDL_CreateRGBSurfaceFrom((void *)data, w, h, 32, w * 4, 0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000);
      SDL_Texture *tex = SDL_CreateTextureFromSurface(renderer, surf);
      return (void *)tex;
    };
    ifd::FileDialog::Instance().DeleteTexture = [](void *tex) {
      SDL_DestroyTexture((SDL_Texture *)tex);
    };
    if (ngs::fs::environment_get_variable("IMGUI_FONT_LOADED") != std::to_string(0)) {
      ngs::fs::environment_set_variable("IMGUI_FONT_LOADED", std::to_string(1));
    }
    ImVec4 clear_color = ImVec4(0.00f, 0.00f, 0.00f, 1.00f);
    string filterNew = imgui_filter(filter, (type == selectFolder));
    SDL_Event e; string result;
    #if defined(_WIN32)
    HWND hWnd = nullptr;
    #elif (defined(__APPLE__) && defined(__MACH__))
    NSWindow *nsWnd = nullptr;
    #elif ((defined(__linux__) && !defined(__ANDROID__)) || (defined(__FreeBSD__) || defined(__DragonFly__) || defined(__NetBSD__) || defined(__OpenBSD__)) || defined(__sun))
    Display *display = nullptr;
    Window xWnd = 0;
    #endif
    uint32_t b = (defcol & 0x00FF0000) >> 16;
    uint32_t g = (defcol & 0x0000FF00);
    uint32_t r = (defcol & 0x000000FF) << 16;
    defcol = r | g | b;
    float picked_color[3] = { ((defcol >> 16) & 0xFF) / 255.0f, ((defcol >> 8) & 0xFF) / 255.0f, (defcol & 0xFF) / 255.0f};
    float hsv[3] = { 0.0f, 0.0f, 1.0f };
    ImGui::ColorConvertRGBtoHSV(picked_color[0], picked_color[1], picked_color[2], hsv[0], hsv[1], hsv[2]);
    while (true) {
      while (SDL_PollEvent(&e)) {
        ImGui_ImplSDL2_ProcessEvent(&e);
      }
      ImGui_ImplSDLRenderer2_NewFrame();
      ImGui_ImplSDL2_NewFrame();
      ImGui::NewFrame();
      ImGui::SetNextWindowPos(ImVec2(0, 0));
      ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, io.DisplaySize.y)); dir = expand_without_trailing_slash(dir);
      if (type == openFile) ifd::FileDialog::Instance().Open("GetOpenFileName", (title.empty()) ? "Open File" : title.c_str(), filterNew.c_str(), false, fname.c_str(), dir.c_str());
      else if (type == openFiles) ifd::FileDialog::Instance().Open("GetOpenFileNames", (title.empty()) ? "Open Files" : title.c_str(), filterNew.c_str(), true, fname.c_str(), dir.c_str());
      else if (type == selectFolder) ifd::FileDialog::Instance().Open("GetDirectory", (title.empty()) ? "Select Directory" : title.c_str(), "", false, fname.c_str(), dir.c_str());
      else if (type == saveFile) ifd::FileDialog::Instance().Save("GetSaveFileName", (title.empty()) ? "Save As" : title.c_str(), filterNew.c_str(), fname.c_str(), dir.c_str());
      else if (type == oneButton) {
        vector<string> buttons;
        buttons.push_back(IFD_OK);
        ImGuiAl::MsgBox msgbox;
        ImGui::PushID("##msgbox");
        msgbox.Init("##msgbox", message.c_str(), buttons, false);
        msgbox.Open();
        int selected = msgbox.Draw();
        switch (selected) {
          case 0: result = ""; break;
          case 1: result = IFD_OK; break;
        }
        ImGui::PopID();
        if (selected) goto finish;
      } else if (type == twoButtons) {
        vector<string> buttons;
        buttons.push_back(IFD_YES);
        buttons.push_back(IFD_NO);
        ImGuiAl::MsgBox msgbox;
        ImGui::PushID("##msgbox");
        msgbox.Init("##msgbox", message.c_str(), buttons, false);
        msgbox.Open();
        int selected = msgbox.Draw();
        switch (selected) {
          case 0: result = ""; break;
          case 1: result = IFD_YES; break;
          case 2: result = IFD_NO; break;
        }
        ImGui::PopID();
        if (selected) goto finish;
      } else if (type == threeButtons) {
        vector<string> buttons;
        buttons.push_back(IFD_YES);
        buttons.push_back(IFD_NO);
        buttons.push_back(IFD_CANCEL);
        ImGuiAl::MsgBox msgbox;
        ImGui::PushID("##msgbox");
        msgbox.Init("##msgbox", message.c_str(), buttons, false);
        msgbox.Open();
        int selected = msgbox.Draw();
        switch (selected) {
          case 0: result = ""; break;
          case 1: result = IFD_YES; break;
          case 2: result = IFD_NO; break;
          case 3: result = IFD_CANCEL; break;
        }
        ImGui::PopID();
        if (selected) goto finish;
      } else if (type == stringInputBox) {
        vector<string> buttons;
        if (ngs::fs::environment_get_variable("IMGUI_DIALOG_CANCELABLE") == std::to_string(1)) {
          buttons.push_back(IFD_OK);
          buttons.push_back(IFD_CANCEL);
        } else {
          buttons.push_back(IFD_OK);
        }
        ImGuiAl::MsgBox msgbox;
        ImGui::PushID("##msgbox");
        string def2 = def;
        string def3 = string_replace_all(def2, " ", "");
        def3 = string_replace_all(def3, "\t", "");
        def3 = string_replace_all(def3, "\n", "");
        def3 = string_replace_all(def3, "\v", "");
        def3 = string_replace_all(def3, "\f", "");
        def3 = string_replace_all(def3, "\r", "");
        def3 = string_replace_all(def3, "\a", "");
        if (def3.empty()) def2 = def3;
        strcpy(msgbox.Default, def2.substr(0, 1023).c_str());
        strcpy(msgbox.Value, msgbox.Default);
        msgbox.Init("##msgbox", message.c_str(), buttons, true);
        msgbox.Open();
        int selected = msgbox.Draw();
        switch (selected) {
          case 0: result = ""; break;
          case 1: result = msgbox.Result; break;
          case 2: result = ""; break;
        }
        ImGui::PopID();
        if (selected) goto finish;
      } else if (type == numberInputBox) {
        vector<string> buttons;
        if (ngs::fs::environment_get_variable("IMGUI_DIALOG_CANCELABLE") == std::to_string(1)) {
          buttons.push_back(IFD_OK);
          buttons.push_back(IFD_CANCEL);
        } else {
          buttons.push_back(IFD_OK);
        }
        ImGuiAl::MsgBox msgbox;
        ImGui::PushID("##msgbox");
        double defnum = strtod(def.c_str(), nullptr);
        if (defnum < DIGITS_MIN) defnum = DIGITS_MIN;
        if (defnum > DIGITS_MAX) defnum = DIGITS_MAX;
        def = remove_trailing_zeros(defnum);
        strcpy(msgbox.Default, def.substr(0, 1023).c_str());
        strcpy(msgbox.Value, msgbox.Default);
        msgbox.Init("##msgbox", message.c_str(), buttons, true);
        msgbox.Open();
        int selected = msgbox.Draw();
        switch (selected) {
          case 0: result = ""; break;
          case 1: result = msgbox.Result; break;
          case 2: result = ""; break;
        }
        ImGui::PopID();
        if (selected) goto finish;
      } else if (type == colorPicker) {
        if (dialog) {
          SDL_SetWindowSize(window, 300, 500);
          SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
          SDL_SetWindowTitle(window, (title.empty()) ? "Color Picker" : title.c_str());
        }
        const ImGuiViewport *viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        ImGuiWindowFlags host_flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::Begin("ColorPicker", nullptr, host_flags);
        const ImGuiStyle &style = ImGui::GetStyle();
        float avail_w = ImGui::GetContentRegionAvail().x;
        float avail_h = ImGui::GetContentRegionAvail().y;
        float button_row_h = ImGui::GetFrameHeight() + style.ItemSpacing.y * 2.0f;
        float controls_below_picker_h = ImGui::GetFrameHeightWithSpacing() * 4.2f;
        float max_picker_h = avail_h - button_row_h - controls_below_picker_h;
        float picker_size  = std::max(100.0f, std::min(avail_w, max_picker_h));
        float total_content_h = picker_size + controls_below_picker_h;
        float workspace_h = avail_h - button_row_h;
        if (workspace_h > total_content_h) {
          ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (workspace_h - total_content_h) * 0.5f);
        }
        if (avail_w > picker_size) {
          ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail_w - picker_size) * 0.5f);
        }
        ImGui::SetNextItemWidth(picker_size);
        if (ImGui::ColorPicker3("##PickerOnly", picked_color, ImGuiColorEditFlags_NoAlpha | ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_DisplayRGB | pikcer_flag)) {
          float new_h, new_s, new_v;
          ImGui::ColorConvertRGBtoHSV(picked_color[0], picked_color[1], picked_color[2], new_h, new_s, new_v);
          if (new_v > 0.0f) {
            if (new_s > 0.0f) {
              hsv[0] = new_h;
            }
            hsv[1] = new_s;
          }
          hsv[2] = new_v;
        }
        float hue_deg = hsv[0] * 360.0f;
        if (avail_w > pikcer_size) {
          ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail_w - pikcer_size) * 0.5f);
        }
        ImGui::SetNextItemWidth(pikcer_size);
        if (ImGui::SliderFloat("##Hue", &hue_deg, 0.0f, 360.0f, IFD_HUE_DEGREES)) {
          hsv[0] = hue_deg / 360.0f;
          ImGui::ColorConvertHSVtoRGB(hsv[0], hsv[1], hsv[2], picked_color[0], picked_color[1], picked_color[2]);
        }
        if (avail_w > picker_size) {
          ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail_w - picker_size) * 0.5f);
        }
        ImGui::SetNextItemWidth(picker_size);
        if (ImGui::SliderFloat("##Saturation", &hsv[1], 0.0f, 1.0f, IFD_SATURATION)) {
          ImGui::ColorConvertHSVtoRGB(hsv[0], hsv[1], hsv[2], picked_color[0], picked_color[1], picked_color[2]);
        }
        if (avail_w > picker_size) {
          ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail_w - picker_size) * 0.5f);
        }
        ImGui::SetNextItemWidth(picker_size);
        if (ImGui::SliderFloat("##Value", &hsv[2], 0.0f, 1.0f, IFD_VALUE)) {
          ImGui::ColorConvertHSVtoRGB(hsv[0], hsv[1], hsv[2], picked_color[0], picked_color[1], picked_color[2]);
        }
        button_row_h = ImGui::GetFrameHeight() + style.ItemSpacing.y * 2.0f;
        float remaining_y = ImGui::GetContentRegionAvail().y;
        if (remaining_y > button_row_h) {
          ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (remaining_y - button_row_h));
        }
        ImGui::Separator();
        if (avail_w > picker_size) {
          ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail_w - picker_size) * 0.5f);
        }
        float single_button_w = (picker_size - style.ItemSpacing.x) * 0.5f;
        if (ImGui::Button(IFD_OK, ImVec2(single_button_w, 0))) {
          int r = (int)(picked_color[0] * 255.0f + 0.5f);
          int g = (int)(picked_color[1] * 255.0f + 0.5f);
          int b = (int)(picked_color[2] * 255.0f + 0.5f);
          result = std::to_string((b << 16) | (g << 8) | r);
          goto finish;
        }
        ImGui::SameLine();
        if (ImGui::Button(IFD_CANCEL, ImVec2(single_button_w, 0))) {
          result = "-1";
          goto finish;
        }
        ImGui::End();
        ImGui::PopStyleVar(2);
      }
      if (ifd::FileDialog::Instance().IsDone("GetOpenFileName")) {
        if (ifd::FileDialog::Instance().HasResult()) {
          result = ifd::FileDialog::Instance().GetResult().string();
        }
        ifd::FileDialog::Instance().Close();
        goto finish;
      } else if (ifd::FileDialog::Instance().IsDone("GetOpenFileNames")) {
        if (ifd::FileDialog::Instance().HasResult()) {
          const std::vector<ghc::filesystem::path>& res = ifd::FileDialog::Instance().GetResults();
          for (const auto& r : res) { message_pump(); result += r.string() + "\n"; }
          if (!result.empty()) result.pop_back();
        }
        ifd::FileDialog::Instance().Close();
        goto finish;
      } else if (ifd::FileDialog::Instance().IsDone("GetDirectory")) {
        if (ifd::FileDialog::Instance().HasResult()) {
          result = ifd::FileDialog::Instance().GetResult().string();
        }
        ifd::FileDialog::Instance().Close();
        goto finish;
      } else if (ifd::FileDialog::Instance().IsDone("GetSaveFileName")) {
        if (ifd::FileDialog::Instance().HasResult()) {
          result = ifd::FileDialog::Instance().GetResult().string();
        }
        ifd::FileDialog::Instance().Close();
        goto finish;
      }
      if (dialog) {
        if (ngs::fs::environment_get_variable("IMGUI_DIALOG_FULLSCREEN") != std::to_string(1) &&
          ngs::fs::environment_get_variable("IMGUI_DIALOG_WIDTH").empty() &&
          ngs::fs::environment_get_variable("IMGUI_DIALOG_HEIGHT").empty() &&
          (type == openFile || type == openFiles || type == saveFile || type == selectFolder)) {
          SDL_SetWindowSize(window, 720, 394);
        }
        #if defined(_WIN32)
        SDL_SysWMinfo system_info;
        SDL_VERSION(&system_info.version);
        if (!SDL_GetWindowWMInfo(window, &system_info)) return "";
        hWnd = system_info.info.win.window;
        #if defined(IFD_USE_SYSTEM_THEME)
        SwitchToDarkThemeRelativeToCurrentTheme(hWnd);
        #endif
        SetWindowLongPtrW(hWnd, GWL_STYLE, GetWindowLongPtrW(hWnd, GWL_STYLE) & ~(WS_MAXIMIZEBOX | WS_MINIMIZEBOX));
        SetWindowLongPtrW(hWnd, GWL_EXSTYLE, GetWindowLongPtrW(hWnd, GWL_EXSTYLE) |
        ((ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").empty()) ? WS_EX_TOPMOST : 0));
        SetWindowPos(hWnd, ((ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").empty()) ?  HWND_TOPMOST : HWND_TOP),
        0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        if (!ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").empty()) {
          if (ngs::fs::environment_get_variable("IMGUI_DIALOG_EMBEDDED") != std::to_string(1))
          EnableWindow((HWND)(void *)(std::uintptr_t)strtoull(
          ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10), false);
          if (IsIconic((HWND)(void *)(std::uintptr_t)strtoull(
          ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10)))
          ShowWindow((HWND)(void *)(std::uintptr_t)strtoull(
          ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10), SW_RESTORE);
          SetWindowLongPtrW(hWnd, GWLP_HWNDPARENT, (LONG_PTR)(std::uintptr_t)strtoull(
          ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10));
          PostMessage(hWnd, WM_SETICON, ICON_SMALL, (LPARAM)GetIcon((HWND)(void *)(std::uintptr_t)strtoull(
          ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10)));
          if (ngs::fs::environment_get_variable("IMGUI_DIALOG_EMBEDDED") == std::to_string(1)) {
            SetWindowLongPtrW((HWND)(void *)(std::uintptr_t)strtoull(
            ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10), GWL_STYLE, 
            (GetWindowLongPtrW((HWND)(void *)(std::uintptr_t)strtoull(
            ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10), GWL_STYLE) | WS_CLIPCHILDREN | WS_CLIPSIBLINGS));
            SetWindowLongPtrW(hWnd, GWL_STYLE, (GetWindowLongPtrW(hWnd, GWL_STYLE) | WS_CHILDWINDOW) & ~WS_POPUP);
            SetParent(hWnd, (HWND)(void *)(std::uintptr_t)strtoull(
            ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10));
            RECT prect; RECT crect; GetClientRect((HWND)(void *)(std::uintptr_t)strtoull(
            ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10), &prect);
            int cw = 0, ch = 0; GetWindowRect(hWnd, &crect);
            cw = crect.right - crect.left; ch = crect.bottom - crect.top;
            MoveWindow(hWnd, (prect.right / 2) - (cw / 2), (prect.bottom / 2) - (ch / 2), cw, ch, true);
            OriginalWndProc = (WNDPROC)SetWindowLongPtrW(hWnd, GWLP_WNDPROC, (LONG_PTR)CustomWndProc);
          }
        }
        #elif (defined(__APPLE__) && defined(__MACH__))
        SDL_SysWMinfo system_info;
        SDL_VERSION(&system_info.version);
        if (!SDL_GetWindowWMInfo(window, &system_info)) return "";
        nsWnd = system_info.info.cocoa.window;
        [[nsWnd standardWindowButton:NSWindowCloseButton] setHidden:NO];
        [[nsWnd standardWindowButton:NSWindowMiniaturizeButton] setHidden:YES];
        [[nsWnd standardWindowButton:NSWindowZoomButton] setHidden:YES];
        [[nsWnd standardWindowButton:NSWindowCloseButton] setEnabled:YES];
        [[nsWnd standardWindowButton:NSWindowMiniaturizeButton] setEnabled:NO];
        [[nsWnd standardWindowButton:NSWindowZoomButton] setEnabled:NO];
        if (!ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").empty()) {
          [(NSWindow *)(void *)(std::uintptr_t)strtoull(
          ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10) 
          addChildWindow:nsWnd ordered:NSWindowAbove];
          [[(NSWindow *)(void *)(std::uintptr_t)strtoull(
          ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10)
          standardWindowButton:NSWindowCloseButton] setEnabled:NO];
        }
        #elif ((defined(__linux__) && !defined(__ANDROID__)) || (defined(__FreeBSD__) || defined(__DragonFly__) || defined(__NetBSD__) || defined(__OpenBSD__)) || defined(__sun))
        SDL_SysWMinfo system_info;
        SDL_VERSION(&system_info.version);
        if (!SDL_GetWindowWMInfo(window, &system_info)) return "";
        display = system_info.info.x11.display;
        if (display) {
          xWnd = system_info.info.x11.window;
          if (!ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").empty()) {
            Window xwindow = (Window)(std::uintptr_t)strtoull(
            ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10);
            XSetTransientForHint(display, xWnd, xwindow);
          }
        }
        #endif
        #if defined(_WIN32)
        if ((!ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").empty() &&
        ngs::fs::environment_get_variable("IMGUI_DIALOG_EMBEDDED") != std::to_string(1)) ||
        ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").empty())
        #endif
        SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        dialog = nullptr;
      }
      ImGui::Render();
      SDL_SetRenderDrawColor(renderer, (Uint8)(clear_color.x * 255), (Uint8)(clear_color.y * 255), (Uint8)(clear_color.z * 255), (Uint8)(clear_color.w * 255));
      SDL_RenderClear(renderer);
      ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer);
      SDL_RenderPresent(renderer);
      if (SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN) {
        SDL_ShowWindow(window);
      }
    }
    finish:
    #if defined(_WIN32)
    if (!ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").empty() &&
    ngs::fs::environment_get_variable("IMGUI_DIALOG_EMBEDDED") != std::to_string(1))
    EnableWindow((HWND)(void *)(std::uintptr_t)strtoull(
    ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10), true);
    #elif (defined(__APPLE__) && defined(__MACH__))
    if (!ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").empty()) {
      [[(NSWindow *)(void *)(std::uintptr_t)strtoull(
      ngs::fs::environment_get_variable("IMGUI_DIALOG_PARENT").c_str(), nullptr, 10)
      standardWindowButton:NSWindowCloseButton] setEnabled:YES];
    }
    #endif
    ImGui_ImplSDLRenderer2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyWindow(window);
    dialog = nullptr;
    window = nullptr;
    return result;
  }

} // anonymous namespace

namespace ngs::im {

  void ifd_load_fonts() {
    if (!fonts.empty()) fonts.clear();
    if (ngs::fs::environment_get_variable("IMGUI_FONT_PATH").empty() && ngs::fs::environment_get_variable("IMGUI_FONT_FILES").empty()) {
      fonts.push_back(ngs::fs::directory_contents_first(ngs::fs::executable_get_directory() + "fonts", "*.ttf;*.otf;*.ttc", false, false));
      while (!fonts[fonts.size() - 1].empty()) {
        message_pump();
        fonts.push_back(ngs::fs::directory_contents_next());
      }
      if (!fonts.empty()) fonts.pop_back();
      ngs::fs::directory_contents_close();
    } else if (!ngs::fs::environment_get_variable("IMGUI_FONT_PATH").empty()) {
      fonts.push_back(ngs::fs::directory_contents_first(ngs::fs::environment_get_variable("IMGUI_FONT_PATH"), "*.ttf;*.otf;*.ttc", false, false));
      while (!fonts[fonts.size() - 1].empty()) {
        message_pump();
        fonts.push_back(ngs::fs::directory_contents_next());
      }
      if (!fonts.empty()) fonts.pop_back();
      ngs::fs::directory_contents_close();
    } else if (!ngs::fs::environment_get_variable("IMGUI_FONT_FILES").empty()) {
      fonts = string_split(string_replace_all(ngs::fs::environment_get_variable("IMGUI_FONT_FILES"), "\r", ""), '\n');
      while (!fonts.empty() && fonts[fonts.size() - 1].empty()) {
        message_pump();
        fonts.pop_back();
      }
    }
  }

  string get_open_filename(string filter, string fname) {
    return file_dialog_helper(((filter.empty()) ? "*.*" : filter), fname, ngs::fs::environment_get_variable(HOME_PATH), "Open", openFile);
  }

  string get_open_filename_ext(string filter, string fname, string dir, string title) {
    return file_dialog_helper(((filter.empty()) ? "*.*" : filter), fname, ((dir.empty()) ? ngs::fs::environment_get_variable(HOME_PATH) : dir), title, openFile);
  }

  string get_open_filenames(string filter, string fname) {
    return file_dialog_helper(((filter.empty()) ? "*.*" : filter), fname, ngs::fs::environment_get_variable(HOME_PATH), "Open", openFiles);
  }
 
  string get_open_filenames_ext(string filter, string fname, string dir, string title) {
    return file_dialog_helper(((filter.empty()) ? "*.*" : filter), fname, ((dir.empty()) ? ngs::fs::environment_get_variable(HOME_PATH) : dir), title, openFiles);
  }

  string get_save_filename(string filter, string fname) {
    return file_dialog_helper(((filter.empty()) ? "*.*" : filter), fname, ngs::fs::environment_get_variable(HOME_PATH), "Save As", saveFile);
  }

  string get_save_filename_ext(string filter, string fname, string dir, string title) {
    return file_dialog_helper(((filter.empty()) ? "*.*" : filter), fname, ((dir.empty()) ? ngs::fs::environment_get_variable(HOME_PATH) : dir), title, saveFile);
  }

  string get_directory(string dname) {
    return file_dialog_helper("", "", ((dname.empty()) ? ngs::fs::environment_get_variable(HOME_PATH) : dname), "Select Directory", selectFolder);
  }

  string get_directory_alt(string capt, string root) {
    return file_dialog_helper("", "", ((root.empty()) ? ngs::fs::environment_get_variable(HOME_PATH) : root), capt, selectFolder);
  }
  
  string show_message(string message) {
    return file_dialog_helper("", "", "", ngs::fs::environment_get_variable("IMGUI_DIALOG_CAPTION"), oneButton, message);
  }

  string show_question(string message) {
    return file_dialog_helper("", "", "", ngs::fs::environment_get_variable("IMGUI_DIALOG_CAPTION"), twoButtons, message);
  }

  string show_question_ext(string message) {
    return file_dialog_helper("", "", "", ngs::fs::environment_get_variable("IMGUI_DIALOG_CAPTION"), threeButtons, message);
  }

  string get_string(string message, string defstr) {
    string result = file_dialog_helper("", "", "", ngs::fs::environment_get_variable("IMGUI_DIALOG_CAPTION"), stringInputBox, message, defstr);
    string result2 = string_replace_all(result, " ", "");
    result2 = string_replace_all(result2, "\t", "");
    result2 = string_replace_all(result2, "\n", "");
    result2 = string_replace_all(result2, "\v", "");
    result2 = string_replace_all(result2, "\f", "");
    result2 = string_replace_all(result2, "\r", "");
    result2 = string_replace_all(result2, "\a", "");
    return ((result2.empty()) ? defstr : result);
  }

  double get_number(string message, double defnum) {
    string strres = file_dialog_helper("", "", "", ngs::fs::environment_get_variable("IMGUI_DIALOG_CAPTION"), numberInputBox, message, remove_trailing_zeros(defnum));
    bool isnumber = (!strres.empty() && ((strres.length() >= 2 && (strres[0] == '-' || strres[0] == '+') && isdigit(strres[1])) || isdigit(strres[0])));
    double result = strtod(((strres.empty() || !isnumber) ? remove_trailing_zeros(defnum).c_str() : strres.c_str()), nullptr);
    if (result < DIGITS_MIN) result = DIGITS_MIN;
    if (result > DIGITS_MAX) result = DIGITS_MAX;
    return result;
  }

  double get_color(double defcol) {
    return (int)strtol(file_dialog_helper("", "", "", "Color Picker", colorPicker, "", "", (int)defcol).c_str(), nullptr, 10);
  }

  double get_color_ext(double defcol, string title) {
    return (int)strtol(file_dialog_helper("", "", "", title, colorPicker, "", "", (int)defcol).c_str(), nullptr, 10);
  }

  double system_get_background_color() {
    RGBValues rgbColor = GetWindowColor();
    return NormalizedRGBTo24BitRGB(rgbColor.red, rgbColor.green, rgbColor.blue);
  }

  double system_get_foreground_color() {
    RGBValues rgbColor = GetTextColor();
    return NormalizedRGBTo24BitRGB(rgbColor.red, rgbColor.green, rgbColor.blue);
  }

  double system_get_accent_color() {
    RGBValues rgbColor = GetAccentColor();
    return NormalizedRGBTo24BitRGB(rgbColor.red, rgbColor.green, rgbColor.blue);
  }

} // namespace ngs::im

void ifd_load_fonts() {
  ngs::im::ifd_load_fonts();
}

char *get_open_filename(char *filter, char *fname) {
  static string result;
  result = ngs::im::get_open_filename(filter, fname);
  return (char *)result.c_str();
}

char *get_open_filename_ext(char *filter, char *fname, char *dir, char *title) {
  static string result;
  result = ngs::im::get_open_filename_ext(filter, fname, dir, title);
  return (char *)result.c_str();
}

char *get_open_filenames(char *filter, char *fname) {
  static string result;
  result = ngs::im::get_open_filenames(filter, fname);
  return (char *)result.c_str();
}

char *get_open_filenames_ext(char *filter, char *fname, char *dir, char *title) {
  static string result;
  result = ngs::im::get_open_filenames_ext(filter, fname, dir, title);
  return (char *)result.c_str();
}

char *get_save_filename(char *filter, char *fname) {
  static string result;
  result = ngs::im::get_save_filename(filter, fname);
  return (char *)result.c_str();
}

char *get_save_filename_ext(char *filter, char *fname, char *dir, char *title) {
  static string result;
  result = ngs::im::get_save_filename_ext(filter, fname, dir, title);
  return (char *)result.c_str();
}

char *get_directory(char *dname) {
  static string result;
  result = ngs::im::get_directory(dname);
  return (char *)result.c_str();
}

char *get_directory_alt(char *capt, char *root) {
  static string result;
  result = ngs::im::get_directory_alt(capt, root);
  return (char *)result.c_str();
}

char *show_message(char *message) {
  static string result;
  result = ngs::im::show_message(message);
  return (char *)result.c_str();
}

char *show_question(char *message) {
  static string result;
  result = ngs::im::show_question(message);
  return (char *)result.c_str();
}

char *show_question_ext(char *message) {
  static string result;
  result = ngs::im::show_question_ext(message);
  return (char *)result.c_str();
}

char *get_string(char *message, char *defstr) {
  static string result;
  result = ngs::im::get_string(message, defstr);
  return (char *)result.c_str();
}

double get_number(char *message, double defnum) {
  return ngs::im::get_number(message, defnum);
}

double get_color(double defcol) {
  return ngs::im::get_color(defcol);
}

double get_color_ext(double defcol, char *title) {
  return ngs::im::get_color_ext(defcol, title);
}

double system_get_background_color() {
  return ngs::im::system_get_background_color();
}

double system_get_foreground_color() {
  return ngs::im::system_get_foreground_color();
}

double system_get_accent_color() {
  return ngs::im::system_get_accent_color();
}
