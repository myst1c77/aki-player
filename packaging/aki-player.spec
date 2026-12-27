Name:           aki-player
Version:        1.2.0
Release:        1%{?dist}
Summary:        Video player with clip selection, upscaling and offline export
License:        GPL-3.0-only AND MIT AND ISC
URL:            https://github.com/myst1c77/aki-player
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake >= 3.22
BuildRequires:  gcc-c++
BuildRequires:  make
BuildRequires:  cmake(Qt6Core) >= 6.6
BuildRequires:  cmake(Qt6Quick)
BuildRequires:  cmake(Qt6LinguistTools)
BuildRequires:  qt6-linguist
BuildRequires:  pkgconfig(mpv) >= 2.3
BuildRequires:  desktop-file-utils
BuildRequires:  /usr/bin/ffmpeg
BuildRequires:  /usr/bin/ffprobe
Requires:       /usr/bin/ffmpeg
Requires:       /usr/bin/ffprobe
Requires:       qt6-qtsvg
Requires:       qt6-qtdeclarative
Requires:       mpv-libs >= 0.38
Recommends:     qt6-qtwayland
Recommends:     rsms-inter-fonts

%description
Aki Player opens local videos through libmpv. Save selected clips or complete
movies with FFmpeg using H.264 or ProRes 422. Playback supports Anime4K
shaders and supports 48, 60 and 120 fps playback. The base package uses
FFmpeg frame blending. Optional NVIDIA backends are built separately.

%prep
%autosetup

%build
%cmake
%cmake_build

%install
%cmake_install

%check
desktop-file-validate %{buildroot}%{_datadir}/applications/io.github.myst1c77.AkiPlayer.desktop
QT_QPA_PLATFORM=offscreen %{buildroot}%{_bindir}/aki-player --version

%files
%{_bindir}/aki-player
%{_datadir}/aki-player-linux/
%{_datadir}/icons/hicolor/scalable/apps/io.github.myst1c77.AkiPlayer.svg
%{_datadir}/applications/io.github.myst1c77.AkiPlayer.desktop
%license %{_datadir}/licenses/aki-player/
%doc %{_datadir}/doc/aki-player/

%changelog
* Sun Dec 27 2026 myst1c77 <105101114+myst1c77@users.noreply.github.com> - 1.2.0-1
- Add clip selection, frame stepping, offline exports and a software playback option

* Mon Dec 21 2026 myst1c77 <105101114+myst1c77@users.noreply.github.com> - 1.1.0-1
- Keep the timeline steady during seeks and show play and pause animations

* Mon Dec 21 2026 myst1c77 <105101114+myst1c77@users.noreply.github.com> - 1.0.0-1
- First Linux release with Anime4K and frame interpolation
