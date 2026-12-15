#ifndef SWOOP_INSTALLER_H
#define SWOOP_INSTALLER_H

/* Installs (or overwrites) a PKG already on disk through the app
 * installer. Returns 0 on success, the PS4 error code on failure. */
int installer_install_pkg(const char *pkg_path);

#endif
