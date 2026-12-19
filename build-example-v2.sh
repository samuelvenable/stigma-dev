#!/bin/sh
# Builds 'Dear ImGui File Dialogs' example project...
cd "${0%/*}/ENIGMAsystem/SHELL";
if [ `uname` = "Darwin" ]; then
  chmod u+x "${0%/*}/ENIGMAsystem/SHELL/Widget_Systems/SDL/imgui.sh" && sh -c "${0%/*}/ENIGMAsystem/SHELL/Widget_Systems/SDL/imgui.sh" && cd "${0%/*}/../..";
  env PATH=$PATH:/opt/homebrew/bin make -C "." Game WORKDIR="./stigma-v2/" CODEGEN="./stigma-v2/" CFLAGS="-I./stigma-v2" CXXFLAGS="-I./stigma-v2" GMODE="Compile" GRAPHICS="OpenGL1" AUDIO="None" COLLISION="None" WIDGETS="SDL" NETWORKING="None" PLATFORM="SDL" TARGET-PLATFORM="MacOSX" CC="clang" CXX="clang++" MAKE="make" COMPILEPATH="MacOSX/MacOSX/Clang" EXTENSIONS=" Universal_System/Extensions/HideErrors" OUTPUTNAME="${0%/*}/build-v2/Dear ImGui File Dialogs"
  install_name_tool -change /opt/local/lib/libiconv.2.dylib /usr/lib/libiconv.2.dylib "${0%/*}/build-v2/Dear ImGui File Dialogs"
  if [ ! -d "${0%/*}/build-v2/assets/fonts" ]; then cp -fr "${0%/*}/fonts/" "${0%/*}/build-v2/assets/fonts/"; fi
elif [ $(uname) = "Linux" ]; then
  chmod u+x "${0%/*}/ENIGMAsystem/SHELL/Widget_Systems/SDL/imgui.sh" && sh -c "${0%/*}/ENIGMAsystem/SHELL/Widget_Systems/SDL/imgui.sh" && cd "${0%/*}/../..";
  make -C "." Game WORKDIR="./stigma-v2/" CODEGEN="./stigma-v2/" CFLAGS="-I./stigma-v2" CXXFLAGS="-I./stigma-v2" GMODE="Compile" GRAPHICS="OpenGL1" AUDIO="None" COLLISION="None" WIDGETS="SDL" NETWORKING="None" PLATFORM="SDL" TARGET-PLATFORM="Linux" CC="gcc" CXX="g++" MAKE="make" COMPILEPATH="Linux/Linux/GNU_GCC_G++" EXTENSIONS=" Universal_System/Extensions/HideErrors" OUTPUTNAME="${0%/*}/build-v2/Dear ImGui File Dialogs"
  if [ ! -d "${0%/*}/build-v2/assets/fonts" ]; then cp -fr "${0%/*}/fonts/" "${0%/*}/build-v2/assets/fonts/"; fi
elif [ $(uname) = "FreeBSD" ]; then
  chmod u+x "${0%/*}/ENIGMAsystem/SHELL/Widget_Systems/SDL/imgui.sh" && sh -c "${0%/*}/ENIGMAsystem/SHELL/Widget_Systems/SDL/imgui.sh" && cd "${0%/*}/../..";
  gmake -C "." Game WORKDIR="./stigma-v2/" CODEGEN="./stigma-v2/" CFLAGS="-I./stigma-v2" CXXFLAGS="-I./stigma-v2" GMODE="Compile" GRAPHICS="OpenGL1" AUDIO="None" COLLISION="None" WIDGETS="SDL" NETWORKING="None" PLATFORM="SDL" TARGET-PLATFORM="FreeBSD" CC="clang" CXX="clang++" MAKE="gmake" COMPILEPATH="FreeBSD/FreeBSD/Clang" EXTENSIONS=" Universal_System/Extensions/HideErrors" OUTPUTNAME="${0%/*}/build-v2/Dear ImGui File Dialogs"
  if [ ! -d "${0%/*}/build-v2/assets/fonts" ]; then cp -fr "${0%/*}/fonts/" "${0%/*}/build-v2/assets/fonts/"; fi
elif [ $(uname) = "DragonFly" ]; then
  chmod u+x "${0%/*}/ENIGMAsystem/SHELL/Widget_Systems/SDL/imgui.sh" && sh -c "${0%/*}/ENIGMAsystem/SHELL/Widget_Systems/SDL/imgui.sh" && cd "${0%/*}/../..";
  gmake -C "." Game WORKDIR="./stigma-v2/" CODEGEN="./stigma-v2/" CFLAGS="-I./stigma-v2" CXXFLAGS="-I./stigma-v2" GMODE="Compile" GRAPHICS="OpenGL1" AUDIO="None" COLLISION="None" WIDGETS="SDL" NETWORKING="None" PLATFORM="SDL" TARGET-PLATFORM="DragonFlyBSD" CC="gcc" CXX="g++" MAKE="gmake" COMPILEPATH="DragonFlyBSD/DragonFlyBSD/GNU_GCC_G++" EXTENSIONS=" Universal_System/Extensions/HideErrors" OUTPUTNAME="${0%/*}/build-v2/Dear ImGui File Dialogs"
  if [ ! -d "${0%/*}/build-v2/assets/fonts" ]; then cp -fr "${0%/*}/fonts/" "${0%/*}/build-v2/assets/fonts/"; fi
elif [ $(uname) = "OpenBSD" ]; then
  chmod u+x "${0%/*}/ENIGMAsystem/SHELL/Widget_Systems/SDL/imgui.sh" && sh -c "${0%/*}/ENIGMAsystem/SHELL/Widget_Systems/SDL/imgui.sh" && cd "${0%/*}/../..";
  gmake -C "." Game WORKDIR="./stigma-v2/" CODEGEN="./stigma-v2/" CFLAGS="-I./stigma-v2" CXXFLAGS="-I./stigma-v2" GMODE="Compile" GRAPHICS="OpenGL1" AUDIO="None" COLLISION="None" WIDGETS="SDL" NETWORKING="None" PLATFORM="SDL" TARGET-PLATFORM="OpenBSD" CC="clang" CXX="clang++" MAKE="gmake" COMPILEPATH="OpenBSD/OpenBSD/Clang" EXTENSIONS=" Universal_System/Extensions/HideErrors" OUTPUTNAME="${0%/*}/build-v2/Dear ImGui File Dialogs"
  if [ ! -d "${0%/*}/build-v2/assets/fonts" ]; then cp -fr "${0%/*}/fonts/" "${0%/*}/build-v2/assets/fonts/"; fi
else
  chmod u+x "${0%/*}/ENIGMAsystem/SHELL/Widget_Systems/SDL/imgui.sh" && sh -c "${0%/*}/ENIGMAsystem/SHELL/Widget_Systems/SDL/imgui.sh" && cd "${0%/*}/../..";
  make -C "." Game WORKDIR="./stigma-v2/" CODEGEN="./stigma-v2/" CFLAGS="-I./stigma-v2" CXXFLAGS="-I./stigma-v2" LDFLAGS="-static-libgcc -static-libstdc++ -static" LDLIBS="-static-libgcc -static-libstdc++ -static" GMODE="Compile" GRAPHICS="OpenGL1" AUDIO="None" COLLISION="None" WIDGETS="SDL" NETWORKING="None" PLATFORM="SDL" TARGET-PLATFORM="Windows" CC="gcc" CXX="g++" MAKE="make" COMPILEPATH="Windows/Windows/GNU_GCC_G++" EXTENSIONS=" Universal_System/Extensions/HideErrors" OUTPUTNAME="${0%/*}/build-v2/Dear ImGui File Dialogs.exe"
  if [ ! -d "${0%/*}/build-v2/assets/fonts" ]; then cp -fr "${0%/*}/fonts/" "${0%/*}/build-v2/assets/fonts/"; fi
fi
