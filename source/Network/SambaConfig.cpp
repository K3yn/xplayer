#include <switch.h>
#include "Network/SambaConfig.h"

#include <cstring>
#include <string>

namespace {

static bool askText(const char* title,
                    const char* guide,
                    const std::string& initial,
                    std::string& output,
                    bool password = false) {
    SwkbdConfig keyboard;
    Result rc = swkbdCreate(&keyboard, 0);

    if (R_FAILED(rc))
        return false;

    swkbdConfigMakePresetDefault(&keyboard);
    swkbdConfigSetHeaderText(&keyboard, title);
    swkbdConfigSetGuideText(&keyboard, guide);
    swkbdConfigSetStringLenMax(&keyboard, 255);

    if (password)
        swkbdConfigSetPasswordFlag(&keyboard, true);

    char buffer[256] = {};

    if (!initial.empty()) {
        std::strncpy(buffer, initial.c_str(), sizeof(buffer) - 1);
    }

    rc = swkbdShow(&keyboard, buffer, sizeof(buffer));

    swkbdClose(&keyboard);

    if (R_FAILED(rc))
        return false;

    output.assign(buffer);
    return true;
}

} // namespace

bool promptSambaPassword(std::string& password) {
    return askText("SMB LOGIN", "Password for this connection only", "", password, true);
}

bool promptSambaServerConfig(const SambaServerConfig* existing,
                             SambaServerConfig& result) {
    SambaServerConfig candidate;

    if (existing)
        candidate = *existing;

    // Nombre que aparecerá en XPLAYER.
    if (!askText("SERVER NAME",
                 "Name shown in XPLAYER",
                 candidate.name,
                 candidate.name))
        return false;

    // Dirección IP o nombre del equipo.
    if (!askText("SERVER ADDRESS",
                 "IP address or host name",
                 candidate.host,
                 candidate.host))
        return false;

    // Usuario de Windows o NAS.
    if (!askText("USERNAME",
                 "Windows / NAS user name",
                 candidate.username,
                 candidate.username))
        return false;

    // Contraseña.
    if (!askText("SAVED PASSWORD (OPTIONAL)",
                 "Blank: ask at login. Entered passwords are saved unencrypted on SD.",
                 "",
                 candidate.password,
                 true))
        return false;

    // Dominio opcional.
    if (!askText("DOMAIN (OPTIONAL)",
                 "Windows domain or PC name; leave empty if not needed",
                 candidate.domain,
                 candidate.domain))
        return false;

    // Solo son obligatorios el nombre y la dirección.
    if (candidate.name.empty() || candidate.host.empty())
        return false;

    result = candidate;
    return true;
}