#pragma once

struct mpv_handle;

// Registra el protocolo smb:// en libmpv para que los ficheros se lean
// a traves de la conexion libsmb2 que mantiene SambaBrowser.
void registerSambaStream(struct mpv_handle* mpv);
