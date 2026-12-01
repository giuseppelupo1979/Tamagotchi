# Copertina di avvio — splash ESP32

Illustrazione generica con nove dei dieci cuccioli del gioco, ricavata solo
dalla grafica del progetto (`previews/creatures-gallery.png`).

- `splash-240x320.png`: copertina per il display ST7789, generata con
  `python3 scripts/render_splash.py` (richiede Pillow).
- `../../src/Splash.h`: pixel RGB565 residenti in flash, generati con
  `python3 scripts/encode_splash.py [immagine.png]` (richiede Pillow).
  Senza argomento usa `splash-240x320.png`; con un altro PNG 240×320 si può
  compilare in locale un firmware con una copertina personale.

All’avvio la copertina rimane visibile per 5 secondi dopo il completamento del
disegno. Menu → Info la mostra di nuovo, senza scadenza; un tocco torna al menu.
La schermata Info mostra anche la versione del firmware e riutilizza il canvas
a due fasce già presente: nessun framebuffer aggiuntivo di 240×320 in RAM.
