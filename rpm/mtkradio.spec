Name:       qt5-qtmultimedia-plugin-mediaservice-mtkradio
Summary:    Qt Multimedia - MediaTek FM Radio media service
Version:    0.1.0
Release:    1
License:    LGPLv2+
URL:        https://github.com/mer-hybris/qt5-qtmultimedia-plugin-mediaservice-mtkradio
Source0:    %{name}-%{version}.tar.bz2
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5Multimedia)

%description
Qt Multimedia - MediaTek FM Radio media service.

%prep
%setup -q -n %{name}-%{version}

%build

%qmake5

%make_build

%install
%qmake5_install

rm -f %{buildroot}%{_libdir}/cmake/Qt5Multimedia/Qt5Multimedia_FMRadioServicePlugin.cmake

%files
%license COPYING
%{_libdir}/qt5/plugins/mediaservice/libqtmedia_mtkradio.so
