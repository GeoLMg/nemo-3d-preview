pkgname=nemo-3d-preview
pkgver=0.1.2
pkgrel=1
pkgdesc='Offline software thumbnails for STL, OBJ and 3MF in Nemo'
url="https://github.com/GeoLMg/nemo-3d-preview"
arch=(x86_64)
license=('GPL-3.0-only')
depends=(glibc gcc-libs libarchive 'libxml2>=2.13' libpng shared-mime-info)
makedepends=(glm)
checkdepends=(python)
optdepends=('nemo: browse models in Nemo')
options=(!debug)
source=(main.cpp mesh.cpp mesh.hpp Makefile nemo-3d.thumbnailer test.py)
build() { make; }
check() { make check; }
package() { make DESTDIR="$pkgdir" install; }
sha256sums=('41406bdc096921681790322f2a4ab51095d889ad804119d574dbb8cfe16ab176'
            'fd8e44553118c47fd55d73cf083c8894dfda2dbcccdf2ff5b1d973117d18abbc'
            '53714c3a5bacab961263fc824f3d93879b77861225250ab08d9d52f6a825dbb7'
            '6cc426f04ccfc7cc6041d87f7f4a07c0647c8945d0557a45448a1b44c4e65937'
            '97aea1fad7843a50644b9d04b9adf865565663beae6fac9591484889b9c57411'
            'd381f89d1cd8041aab014e9f5a3849ec2b6a4fe316be50f50bdabcafeaec4257')
