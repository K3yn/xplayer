#pragma once

#include "Network/SambaConnection.h"

// Muestra el teclado del sistema para crear o editar un perfil SMB.
// Si existing es nullptr, crea un perfil nuevo.
// Devuelve false si el usuario cancela cualquier campo.
bool promptSambaPassword(std::string& password);

bool promptSambaServerConfig(const SambaServerConfig* existing,
                             SambaServerConfig& result);
