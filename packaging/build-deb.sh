#!/usr/bin/env bash
set -euo pipefail

VERSION="${1:-1.0.0}"
PKG_NAME="phoenix-zero"
ARCH="arm64"
STAGE="build/deb-stage"
OUT_DIR="dist"
DEB_FILE="${OUT_DIR}/${PKG_NAME}_${VERSION}_${ARCH}.deb"

rm -rf "${STAGE}"
mkdir -p "${STAGE}/DEBIAN" \
         "${STAGE}/usr/bin" \
         "${STAGE}/usr/share/APPLaunch/applications" \
         "${STAGE}/usr/share/APPLaunch/share/images" \
         "${STAGE}/usr/share/doc/${PKG_NAME}" \
         "${OUT_DIR}"

install -m 0755 "build/cp0/${PKG_NAME}" "${STAGE}/usr/bin/${PKG_NAME}"
install -m 0644 "packaging/phoenix-zero.desktop" "${STAGE}/usr/share/APPLaunch/applications/${PKG_NAME}.desktop"
python3 packaging/make-icon.py "${STAGE}/usr/share/APPLaunch/share/images/${PKG_NAME}.png"
chmod 0644 "${STAGE}/usr/share/APPLaunch/share/images/${PKG_NAME}.png"
install -m 0644 "README.md" "${STAGE}/usr/share/doc/${PKG_NAME}/README.md"

cat > "${STAGE}/DEBIAN/control" <<EOF
Package: ${PKG_NAME}
Version: ${VERSION}
Section: games
Priority: optional
Architecture: ${ARCH}
Maintainer: Phoenix Zero <phoenix-zero@localhost>
Depends: libc6 (>= 2.36)
Recommends: libasound2 | libasound2t64
Description: Faithful 1980 arcade Phoenix recreation for M5Stack Cardputer Zero
 Native 60 FPS C11 framebuffer recreation of the classic 1980 Amstar/Centuri
 arcade fixed-shooter Phoenix, featuring all 5 stages (small birds, fast wave,
 hatching eggs & giant Phoenixes with destructible regenerating wings, and the
 descending Mothership boss with rotating conveyor shield), deflector force
 field with 5-second cooldown, and real-time synthesized Romance de Amor,
 Fur Elise, and arcade sound effects over ALSA.
EOF

dpkg-deb --root-owner-group --build "${STAGE}" "${DEB_FILE}"
echo "Built Debian package: ${DEB_FILE}"
ls -lh "${DEB_FILE}"
