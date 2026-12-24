#!/bin/sh
# Installs the compiler and the system libraries Allegro is built against.
# Allegro and cglm themselves are downloaded by CMake.
set -eu

SUDO=
[ "$(id -u)" -eq 0 ] || SUDO=sudo

. /etc/os-release

case " $ID ${ID_LIKE:-} " in
*" fedora "*)
    $SUDO dnf install -y gcc gcc-c++ make cmake git pkgconf-pkg-config \
        libX11-devel libXcursor-devel libXrandr-devel libXi-devel \
        libXinerama-devel libglvnd-devel mesa-libGLU-devel \
        libpng-devel libjpeg-turbo-devel freetype-devel \
        libvorbis-devel flac-devel openal-soft-devel \
        alsa-lib-devel pulseaudio-libs-devel gtk3-devel
    ;;
*" debian "* | *" ubuntu "*)
    $SUDO apt-get update
    $SUDO apt-get install -y build-essential cmake git ca-certificates \
        pkg-config libx11-dev libxcursor-dev libxrandr-dev libxi-dev \
        libxinerama-dev libgl1-mesa-dev libglu1-mesa-dev \
        libpng-dev libjpeg-dev libfreetype-dev \
        libvorbis-dev libflac-dev libopenal-dev \
        libasound2-dev libpulse-dev libgtk-3-dev
    ;;
*" arch "*)
    $SUDO pacman -Syu --needed --noconfirm base-devel cmake git \
        libx11 libxcursor libxrandr libxi libxinerama mesa glu \
        libpng libjpeg-turbo freetype2 libvorbis flac openal \
        alsa-lib libpulse gtk3
    ;;
*" void "*)
    $SUDO xbps-install -Sy base-devel cmake git pkg-config \
        libX11-devel libXcursor-devel libXrandr-devel libXi-devel \
        libXinerama-devel MesaLib-devel glu-devel \
        libpng-devel libjpeg-turbo-devel freetype-devel \
        libvorbis-devel libflac-devel libopenal-devel \
        alsa-lib-devel pulseaudio-devel gtk+3-devel
    ;;
*)
    echo "Unsupported distribution: $ID (see README.md)" >&2
    exit 1
    ;;
esac
