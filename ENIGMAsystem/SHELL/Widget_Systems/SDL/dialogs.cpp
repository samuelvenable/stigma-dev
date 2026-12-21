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

#include <string>
#include <cstdlib>
#include <cstdio>

#include "Widget_Systems/SDL/apifiledialogs/filedialogs.hpp"
#include "Widget_Systems/SDL/dialogs.h"
#include "Widget_Systems/widgets_mandatory.h"
#include "Platforms/General/PFwindow.h"
#include "Universal_System/directoryglobals.h"
#include "Universal_System/estring.h"
#include "Universal_System/fileio.h"
#include "Platforms/SDL/Window.h"
#include "OpenGLHeaders.h"

using std::string;

namespace enigma {

  bool widget_system_initialize() {
    return true;
  }

}

namespace enigma_user {

int widget_get_theme() {
  return (ngs::fs::environment_get_variable("IMGUI_DIALOG_THEME").empty() ? -2 : 
  (int)strtol(ngs::fs::environment_get_variable("IMGUI_DIALOG_THEME").c_str(), nullptr, 10));
}

bool widget_set_theme(int theme) {
  return ngs::fs::environment_set_variable("IMGUI_DIALOG_THEME", std::to_string(theme));
}

void show_info(string info, int bgcolor, int left, int top, int width, int height, bool embedGameWindow, bool showBorder, bool allowResize, bool stayOnTop, bool pauseGame, string caption) { }

void show_info() { }

int show_debug_message(string errortext, MESSAGE_TYPE type) {
  #ifndef DEBUG_MODE
  errortext += "\n";
  fputs(errortext.c_str(), stderr);
  fflush(stderr);
  #endif
  if (type == MESSAGE_TYPE::M_FATAL_ERROR || 
    type == MESSAGE_TYPE::M_FATAL_USER_ERROR) {
    string ok = environment_get_variable("IMGUI_YES");
    string caption = environment_get_variable("IMGUI_DIALOG_CAPTION");
    environment_set_variable("IMGUI_DIALOG_CAPTION", "Fatal Error");
    environment_set_variable("IMGUI_OK", "Abort");
    show_message(errortext);
    environment_set_variable("IMGUI_DIALOG_CAPTION", caption);
    environment_set_variable("IMGUI_OK", ok);
    abort();
  } else if (type == MESSAGE_TYPE::M_ERROR || 
      type == MESSAGE_TYPE::M_USER_ERROR) {
    string yes = environment_get_variable("IMGUI_YES");
    string no = environment_get_variable("IMGUI_NO");
    string caption = environment_get_variable("IMGUI_DIALOG_CAPTION");
    environment_set_variable("IMGUI_DIALOG_CAPTION", "Error");
    environment_set_variable("IMGUI_YES", "Abort");
    environment_set_variable("IMGUI_NO", "Ignore");
    bool question = show_question(errortext);
    environment_set_variable("IMGUI_DIALOG_CAPTION", caption);
    environment_set_variable("IMGUI_YES", yes);
    environment_set_variable("IMGUI_NO", no);
    if (question) abort();
  }
  return -1;
}

int show_message(const string &message) {
  if (!enigma_user::window_get_caption().empty() && 
    enigma_user::environment_get_variable("IMGUI_DIALOG_CAPTION").compare("Error") &&
    enigma_user::environment_get_variable("IMGUI_DIALOG_CAPTION").compare("Fatal Error")) {
    enigma_user::environment_set_variable("IMGUI_DIALOG_CAPTION", enigma_user::window_get_caption());
  }
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  ::show_message((char *)message.c_str());
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  return 1;
}

bool show_question(string message) {
  if (!enigma_user::window_get_caption().empty() && 
    enigma_user::environment_get_variable("IMGUI_DIALOG_CAPTION").compare("Error") &&
    enigma_user::environment_get_variable("IMGUI_DIALOG_CAPTION").compare("Fatal Error")) {
    enigma_user::environment_set_variable("IMGUI_DIALOG_CAPTION", enigma_user::window_get_caption());
  }
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  string result = ::show_question((char *)message.c_str());
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  string yes = (environment_get_variable("IMGUI_YES").empty() ? "Yes" : environment_get_variable("IMGUI_YES"));
  return ((result == yes) ? true : false);
}

int show_message_ext(string message, string button1, string button2, string button3) {
  if (!enigma_user::window_get_caption().empty() && 
    enigma_user::environment_get_variable("IMGUI_DIALOG_CAPTION").compare("Error") &&
    enigma_user::environment_get_variable("IMGUI_DIALOG_CAPTION").compare("Fatal Error")) {
    enigma_user::environment_set_variable("IMGUI_DIALOG_CAPTION", enigma_user::window_get_caption());
  }
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  string orig_ok = environment_get_variable("IMGUI_OK");
  string orig_yes = environment_get_variable("IMGUI_YES");
  string orig_no = environment_get_variable("IMGUI_NO");
  string orig_cancel = environment_get_variable("IMGUI_CANCEL");
  environment_set_variable("IMGUI_OK", button1);
  environment_set_variable("IMGUI_YES", button1);
  environment_set_variable("IMGUI_NO", button2);
  environment_set_variable("IMGUI_CANCEL", button3);
  string result;
  if (button1.empty() && button2.empty() && button3.empty()) {
    environment_set_variable("IMGUI_OK", "OK");
    result = ::show_message((char *)message.c_str());
  } else if (!button1.empty() && button2.empty() && button3.empty()) result = ::show_message((char *)message.c_str());
  else if (!button1.empty() && !button2.empty() && button3.empty()) result = ::show_question((char *)message.c_str());
  else if (!button1.empty() && !button2.empty() && !button3.empty()) result = ::show_question_ext((char *)message.c_str());
  environment_set_variable("IMGUI_OK", orig_ok);
  environment_set_variable("IMGUI_YES", orig_yes);
  environment_set_variable("IMGUI_NO", orig_no);
  environment_set_variable("IMGUI_CANCEL", orig_cancel);
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  string ok = (environment_get_variable("IMGUI_OK").empty() ? "OK" : environment_get_variable("IMGUI_OK"));
  string yes = (environment_get_variable("IMGUI_YES").empty() ? "Yes" : environment_get_variable("IMGUI_YES"));
  string no = (environment_get_variable("IMGUI_NO").empty() ? "No" : environment_get_variable("IMGUI_NO"));
  return ((result == ok || result == yes) ? 1 : ((result == no) ? 2 : 3));
}

std::string get_string(std::string message, std::string defstr) {
  if (!enigma_user::window_get_caption().empty() && 
    enigma_user::environment_get_variable("IMGUI_DIALOG_CAPTION").compare("Error") &&
    enigma_user::environment_get_variable("IMGUI_DIALOG_CAPTION").compare("Fatal Error")) {
    enigma_user::environment_set_variable("IMGUI_DIALOG_CAPTION", enigma_user::window_get_caption());
  }
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  std::string result = ::get_string((char *)message.c_str(), (char *)defstr.c_str());
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  return result;
}

double get_number(std::string message, double defnum) {
  if (!enigma_user::window_get_caption().empty() && 
    enigma_user::environment_get_variable("IMGUI_DIALOG_CAPTION").compare("Error") &&
    enigma_user::environment_get_variable("IMGUI_DIALOG_CAPTION").compare("Fatal Error")) {
    enigma_user::environment_set_variable("IMGUI_DIALOG_CAPTION", enigma_user::window_get_caption());
  }
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  double result = ::get_number((char *)message.c_str(), defnum);
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  return result;
}

double get_integer(std::string message, double defint) {
  return get_number(message, defint);
}

string get_open_filename(string filter, string fname) {
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  string result = ::get_open_filename((char *)filter.c_str(), (char *)fname.c_str());
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  return result;
}

string get_open_filename_ext(string filter, string fname, string title, string dir) {
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  string result = ::get_open_filename_ext((char *)filter.c_str(), (char *)fname.c_str(), (char *)title.c_str(), (char *)dir.c_str());
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  return result;
}

string get_open_filenames(string filter, string fname) {
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  string result = ::get_open_filenames((char *)filter.c_str(), (char *)fname.c_str());
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  return result;
}

string get_open_filenames_ext(string filter, string fname, string title, string dir) {
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  string result = ::get_open_filenames_ext((char *)filter.c_str(), (char *)fname.c_str(), (char *)title.c_str(), (char *)dir.c_str());
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  return result;
}

string get_save_filename(string filter, string fname) {
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  string result = ::get_save_filename((char *)filter.c_str(), (char *)fname.c_str());
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  return result;
}

string get_save_filename_ext(string filter, string fname, string title, string dir) {
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  string result = ::get_save_filename_ext((char *)filter.c_str(), (char *)fname.c_str(), (char *)title.c_str(), (char *)dir.c_str());
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  return result;
}

string get_directory(string dname) {
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  string result = ::get_directory((char *)dname.c_str());
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  return result;
}

string get_directory_alt(string capt, string root) {
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  string result = ::get_directory_alt((char *)capt.c_str(), (char *)root.c_str());
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  return result;
}

double get_color(double defcol) {
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  double result = ::get_color(defcol);
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  return result;
}

double get_color_ext(double defcol, std::string title) {
  enigma_user::environment_set_variable("IMGUI_DIALOG_PARENT", std::to_string((std::uint64_t)(void *)enigma_user::window_handle()));
  double result = ::get_color_ext(defcol, (char *)title.c_str());
  SDL_GL_MakeCurrent(enigma::windowHandle, enigma::sdl_gl_context);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  SDL_GL_SwapWindow(enigma::windowHandle);
  SDL_RaiseWindow(enigma::windowHandle);
  return result;
}

double system_get_background_color() {
  return ::system_get_background_color();
}

double system_get_foreground_color() {
  return ::system_get_foreground_color();
}

double system_get_accent_color() {
  return ::system_get_accent_color();
}

} // namespace enigma_user
