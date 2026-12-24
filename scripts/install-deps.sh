#!/bin/sh
# Installs the compiler and the development files SDL3 is built against:
# X11, Wayland (libdecor), OpenGL/EGL, ALSA, PulseAudio, PipeWire, udev and
# D-Bus. SDL3, SDL_mixer and cglm themselves are downloaded by CMake. The lists
# follow SDL's docs/README-linux.md. A missing X11 extension stops the
# configure step (XScreenSaver is just left out); a missing audio library
# builds a game without that backend.
#
# Not yet used for a full build on any distribution: the package names were
# looked up, the lists as a whole are unverified.
set -eu

SUDO=
[ "$(id -u)" -eq 0 ] || SUDO=sudo

. /etc/os-release

case " $ID ${ID_LIKE:-} " in
*" fedora "*)
    $SUDO dnf install -y gcc make cmake git pkgconf-pkg-config \
        alsa-lib-devel pulseaudio-libs-devel pipewire-devel \
        libX11-devel libXext-devel libXrandr-devel libXcursor-devel \
        libXfixes-devel libXi-devel libXScrnSaver-devel libXtst-devel \
        libxkbcommon-devel wayland-devel wayland-protocols-devel \
        libdecor-devel libdrm-devel mesa-libgbm-devel libglvnd-devel \
        mesa-libGL-devel mesa-libEGL-devel dbus-devel systemd-devel \
        libusb1-devel
    ;;
*" debian "* | *" ubuntu "*)
    # Ubuntu 22.04 names; also in Ubuntu 24.04 and Debian 12 and 13.
    $SUDO apt-get update
    $SUDO apt-get install -y build-essential cmake git ca-certificates \
        pkg-config libasound2-dev libpulse-dev libpipewire-0.3-dev \
        libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev \
        libxi-dev libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev \
        wayland-protocols libdecor-0-dev libdrm-dev libgbm-dev \
        libgl1-mesa-dev libgles2-mesa-dev libegl1-mesa-dev libdbus-1-dev \
        libudev-dev libusb-1.0-0-dev
    ;;
*" arch "*)
    $SUDO pacman -Syu --needed --noconfirm base-devel cmake git \
        alsa-lib libpulse pipewire libx11 libxext libxrandr libxrender \
        libxcursor libxfixes libxi libxss libxtst libxkbcommon wayland \
        wayland-protocols libdecor libdrm mesa libglvnd dbus systemd-libs \
        libusb
    ;;
*" void "*)
    $SUDO xbps-install -Sy base-devel cmake git pkg-config \
        alsa-lib-devel pulseaudio-devel pipewire-devel \
        libX11-devel libXext-devel libXrandr-devel libXcursor-devel \
        libXfixes-devel libXi-devel libXScrnSaver-devel libXtst-devel \
        libxkbcommon-devel wayland-devel wayland-protocols libdecor-devel \
        libdrm-devel libgbm-devel libglvnd-devel MesaLib-devel dbus-devel \
        eudev-libudev-devel libusb-devel
    ;;
*)
    echo "Unsupported distribution: $ID (see README.md)" >&2
    exit 1
    ;;
esac
