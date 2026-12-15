#ifndef SWOOP_BGFT_H
#define SWOOP_BGFT_H

/* Installs a PKG already present on disk through the app installer.
 * Returns 0 on success, the PS4 error code on failure. */
int bgft_install_pkg(const char *pkg_path);

#endif
