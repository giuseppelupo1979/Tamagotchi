# Collaudo — 11 ottobre 2026

## Aggiornamento v4 — gioco remoto e famiglia

- Servizio HTTPS pubblicato su `https://labs.giuseppelupo.net/tamagotchi/` e scheda
  aggiunta alla homepage Labs, conservando gli altri due progetti. Container isolato,
  limite 256 MB; prima misura circa 20 MB. Database e credenziali persistenti separati.
- Migrazione reale v3→v4: conservati Luna e Coco e i relativi progressi. Copia privata
  del firmware v3.1 e della NVS prima del caricamento. Vecchi slot v3 preservati.
- Test C++ con AddressSanitizer/UndefinedBehaviorSanitizer superati: simulazione,
  tè, doppia copia, migrazione v2/v3→v4, generazioni e dati dei comandi persistenti.
- Test API su database temporaneo: QR monouso anche dopo nuovi poll, conferma sul
  dispositivo, origine delle richieste, accesso a un solo cucciolo, funzioni genitore,
  coda seriale, reinvio con lo stesso ID, scadenza e conferma tardiva, premi singoli,
  generazione cambiata, import/export validati, revoca e offline.
- Avvisi testati con trasporto push simulato: soglia, deduplicazione di sei ore,
  fascia silenziosa e pausa. Non è stata verificata la ricezione su un telefono reale.
- QR effettivamente renderizzato dall’ESP32, acquisito via USB e decodificato con
  Apple Vision. Abbinamento del browser e conferma attraverso il percorso touch USB.
- Cure dal browser reale: bagno di Luna confermato a pulizia 100 anche via seriale,
  senza cambiare Coco; rito del tè completato, premio confermato dal dispositivo.
- Pausa vacanze attivata da browser. Copia corrente creata, scaricata e ripristinata:
  confronto seriale dei due cuccioli identico a prima. Importazione validata nei test API.
- Test dei percorsi firmware in RAM, senza scrivere le partite: adozione, reset,
  tè, comandi remoti duplicati, generazione obsoleta, pausa e isolamento dei profili.
- OTA reale da 4.0.0 a 4.0.1 e poi 4.0.2. Il primo test ha individuato il collegamento
  C errato dell’hook di verifica, che lasciava confermare troppo presto l’immagine.
  Corretto con `extern "C"`; simbolo forte verificato nel binario. Ripetendo la prova,
  un reset hardware prima della conferma della 4.0.2 ha riportato la scheda alla 4.0.1.
  Successiva installazione 4.0.2 completa e riavvio di verifica superati, dati invariati.
- Corretto l’ordine OTA: ID e risultato vengono salvati e confermati al server prima
  del download; attesa della conferma limitata a 30 secondi. Provata anche la richiesta
  con versione già aggiornata: esito “Nessun nuovo firmware”, senza riavvio.
- Durante il portale Wi-Fi, sincronizzazione sospesa: il sito ha rilevato offline
  e l’API ha risposto 409 a una cura. Il gioco locale e i salvataggi restano autonomi.
- Due problemi emersi nel collaudo Wi-Fi: SSID associato ancora vuoto durante la
  connessione iniziale (ora si controlla la configurazione persistente); chiusura
  ripetuta di un portale già terminato nella libreria WiFiManager (ora protetta).
  Nel recupero del backup il campo SSID includeva una lunghezza iniziale: corretta
  la lettura dello strumento privato, senza pubblicare credenziali nei sorgenti.

- Accesso bambino provato anche in un secondo browser abbinato: soltanto Luna
  visibile, area genitore assente, dati di Coco omessi e comando su Coco respinto
  con HTTP 403. Accesso temporaneo revocato dopo il test.
- Revisione finale installata: **4.0.4**, 1.281.118 byte di programma (65%),
  globali 52.264 byte (15%). Hash USB verificato; manifest OTA sul server allineato.
- Configurazione Wi-Fi effettivamente riprovata sulla 4.0.4: portale HTTP reale,
  salvataggio della rete DeskBuddy, riconnessione, chiusura del portale anche dopo
  il completamento automatico e riavvio. Nessun crash; rete e cloud nuovamente online.
- Riavvio hardware finale superato con entrambi i cuccioli e parametri identici;
  log `previews/v4.0.4-restart-check.txt`. La correzione del portale non cambia il
  percorso OTA e rollback collaudato sulla 4.0.2.

Limiti delle prove: i tocchi di collaudo sono inviati via USB alle stesse funzioni
usate dal touch; non sostituiscono una prova manuale sul display. Non è stata tolta
fisicamente alimentazione durante una scrittura NVS o flash OTA. Il rollback provato
riguarda l’avvio interrotto prima della conferma, non bug successivi dopo la conferma.
La compatibilità e la consegna push effettiva dipendono dal telefono e dal consenso.
Le schermate web sono catture di un browser in formato mobile, non fotografie di un telefono.

## Aggiornamento v3.1 — Tè all’alba

- Pappa apre un menu con il pasto abituale e il nuovo rito sul balcone.
- Tre azioni sequenziali: versare, soffiare e brindare/bere. Animazioni di
  teiera, vapore, tazze, mano e cucciolo; alba di 24 secondi, uccellini e foglie.
- Quattro profumi/frasi finali alternati, disponibili a ogni ora senza rete.
- +8 allegria e un punto cura al primo brindisi completato; salvataggio NVS
  immediato. Ulteriori sorsi nella stessa visita non ripetono il premio.
  Nessuna modifica alla struttura dei dati persistenti v3.
- Test nativi con AddressSanitizer/UndefinedBehaviorSanitizer passati:
  simulazione, memoria e nuovo `tests/tea_test.cpp` (tempi, tocchi ripetuti,
  premio unico, riavvolgimento millis, nuovo rito, sonno/morte e limiti).
- Test dei percorsi effettivi di UI sul microcontrollore, in RAM con scritture
  disabilitate: pappa normale, tre gesti, premio unico, uscita, cambio profilo
  durante il versamento, oltre a Ricomincia e nuova adozione. `UI TEST OK`.
- Screenshot reali acquisiti e controllati: `previews/tea-menu.png`,
  `tea-pour.png`, `tea-cool.png`, `tea-toast.png`, `tea-sip.png`, `tea-dawn.png`.
  Verificati il testo, le tazze, la teiera, la scena e personaggi di sagoma
  diversa (gatto, coniglio, dinosauro, axolotl). Le anteprime usano il nome
  temporaneo Leo e ripristinano immediatamente i dati reali.
- Compilazione finale: 1.003.928 byte (51% flash), globali 48.904 byte (14%).
  Un solo buffer grafico 240×160, come nella versione già funzionante.
- Upload finale verificato con hash corretto; test UI ripetuto sulla versione
  finale con esito positivo. Riavvio hardware RTS superato: profilo selezionato
  e tutti i parametri riportati dei due cuccioli identici prima/dopo.
  Log separato: `previews/v3.1-restart-check.txt`.

Backup del firmware precedente: `backups/tamagotchi-v3-before-tea.bin`.
Non è stato eseguito un azzeramento delle partite di Luna e Coco.
La fluidità e i tocchi fisici della nuova scena restano da valutare sul display;
il test UI richiama le funzioni firmware e non aziona fisicamente il touch.

## Aggiornamento v3 — Ricomincia e memoria non volatile

Installato l'11 ottobre 2026 dopo la conferma dell'utente che la v2 funziona bene.

- Nuovo percorso Menu → Ricomincia → conferma, disponibile anche con cucciolo vivo.
- Migrazione v2→v3 riuscita sulla scheda: conservati Luna (coniglio) e Coco
  (dinosauro), con parametri e stato di vita/sonno correnti.
- Due salvataggi NVS alternati, con checksum, sequenza e rilettura dopo scrittura.
- Gioco in pausa durante lo spegnimento; conservati anche profilo selezionato
  e scelte parziali dell'adozione.
- Compilazione: 997.028 byte (50%), variabili globali 48.888 byte (14%).
  Upload verificato con hash corretto.
- Test C++ della simulazione e del salvataggio passati con sanitizzatori:
  migrazione, reset isolato, copia danneggiata, selezione della copia più recente,
  limiti del formato e riavvolgimento del contatore di sequenza.
- Collaudo del percorso touch tramite le stesse funzioni firmware, su una copia
  temporanea in RAM: apertura menu, annullamento, conferma reset di un profilo,
  preservazione dell'altro, nuova scelta di specie e nome. Esito `UI TEST OK`;
  nessuna scrittura dei salvataggi reali durante questo test.
- Screenshot reali controllati: `previews/v3-menu.png`, `previews/v3-restart.png`.
- Riavvio hardware via RTS con confronto automatico: **tutti i parametri
  riportati dei due cuccioli e il profilo 2 selezionato sono rimasti identici**.
  Log in `previews/v3-restart-check.txt`; ripetibile con
  `python3 scripts/verify_restart.py` (riavvia effettivamente la scheda).
- Il confronto è stato eseguito con reset hardware, non interrompendo
  fisicamente il cavo durante una scrittura. La copia danneggiata è simulata
  nei test del formato; non sono stati corrotti i salvataggi reali dei bambini.

Backup privati pre-aggiornamento: `backups/tamagotchi-v2-before-restart.bin`
e `backups/nvs-before-v3.bin`. L'originale DeskBuddy resta conservato.

## Collaudo precedente — v2

Firmware v2 con adozione indipendente, dieci specie, venti nomi, animazioni
variabili e tre minigiochi. Sorgenti nella cartella Tamagotchi.

- ESP32-D0WD-V3 rev. 3.1, flash 4 MB, seriale `/dev/cu.usbserial-2140`.
- Arduino ESP32 3.3.11; partizioni `min_spiffs`, upload 115200 baud.
- Compilazione riuscita: 993.244 byte (50% della partizione applicativa);
  48.872 byte di variabili globali (14%).
- Caricamento riuscito con `Hash of data verified` e riavvio via RTS.
- Avvio v2 confermato via USB; ora NTP sincronizzata e scrittura NVS riuscita.
- Circa 148 KB di heap libero dopo avvio e dopo il controllo di 36 scene.
- Le due schede risultavano ancora non adottate dopo il controllo: le
  anteprime non hanno modificato i salvataggi.

## Verifiche software e grafiche

Test nativi C++ passati anche con AddressSanitizer e UndefinedBehaviorSanitizer:
indipendenza, cure, sonno, malattia, morte, recupero del tempo, limiti dei
valori, otto ore di scuola e una settimana di crescita con cure regolari.

Acquisite dall'ESP32, non ricostruite come mockup:

- schermata iniziale di adozione;
- tutte e dieci le specie in 240×320;
- quattro varianti distinte per pappa, bagno, sonno e cura;
- dieci fotogrammi distinti di un'animazione del bagno.

Gallerie in `previews/creatures-gallery.png` e
`previews/activities-gallery.png`; animazione dimostrativa in
`previews/bath-animation.gif`. La GIF campiona dieci fotogrammi, non misura
il frame rate dal vivo. Le anteprime delle attività usano temporaneamente
un cucciolo chiamato Leo senza memorizzarlo.

Il framebuffer a 16 bit dell'intero display non entra in un unico blocco
allocabile della RAM disponibile. La versione installata disegna due fasce
da 240×160 (76.800 byte riutilizzati), mantenendo i colori RGB565.
Controllata visivamente la continuità tra le due fasce.

La prima lettura USB della flash completa è fallita per un errore di dati.
La seconda lettura, in blocchi da 256 KB, è terminata correttamente. Dump
originale di DeskBuddy completo (4.194.304 byte) verificato tramite SHA-256
nella cartella privata `backups/`. Schema partizioni DeskBuddy/Tamagotchi identico.

## Verifiche fisiche

L'utente ha confermato che la v1 era visibile e ne ha usato cure e minigioco.
Ha richiesto una revisione sostanziale dell'esperienza, implementata nella v2.
La fluidità e l'intero percorso touch della v2 devono essere confermati
manualmente sul dispositivo: l'acquisizione del framebuffer verifica il
rendering, non l'esperienza fisica del pannello resistivo.

## Portale pubblico e account — v5, 11 ottobre 2026

- Presentazione pubblicata sul VPS Labs in `/tamagotchi/`, con firma Giuseppe Lupo nella prima schermata e nel footer; homepage Labs aggiornata senza duplicare la scheda. Pagina locale usata soltanto come anteprima.
- Browser reale: registrazione, visualizzazione codice di recupero, adozione dell’axolotl Mochi, cura e salvataggio; layout verificato a 390×844 e 1440×1050 senza overflow orizzontale. Corretto il pattern HTML del nickname per le espressioni regolari moderne del browser.
- API: isolamento di partite, comandi e backup tra due account; password/recovery, rotazione del codice e revoca sessioni; origine delle richieste; adozione e limiti; istanza online autonoma, pausa, ripristino e cancellazione. Credenziali hardware personali, revoca e QR con accessi limitati.
- Protocollo: prima adozione dal server, snapshot in entrambe le direzioni, ritrasmissioni idempotenti, conflitti con salvataggio della copia locale e priorità online; una richiesta di un altro utente non può revocare il dispositivo. Dopo una modifica online anche un poll senza modifiche riceve lo stato attuale.
- Prova **sull’ESP32 reale con account temporaneo** e firmware 5.0.1: ricevuta l’adozione di Mochi, ricevuta dal web una pappa (energia 94), inviato al sito un bagno locale (pulizia 100, energia 91), verificata la riconnessione. Ripristinata poi la NVS originale con Luna/Coco e la credenziale familiare; eliminati account e backup di prova. Log `previews/v5-online-device-e2e.txt`. Non sono simulazioni di dispositivo.
- Firmware compilato per l’hardware esistente, caricato via USB e verificato con self-test in RAM e riavvio hardware. V4 NVS rimane byte-compatibile; checkpoint cloud in namespace separato. I test di snapshot e risposte obsolete non modificano i salvataggi reali.
- Il codice legacy resta coperto dalla suite esistente: le partite familiari non sono convertite automaticamente in account online. OTA/rollback restano quelli verificati nella fase v4; non si presenta il nuovo rilascio USB come una nuova prova OTA.

### Energia — revisione 5.0.2

Segnalazione dell’utente: indicatore apparentemente immobile. Oltre ai tempi lenti e alle attività inizialmente prive di effetti, il nuovo server azzerava il riferimento temporale dopo ogni azione. Corretto: cure online e cure da ESP32 non spostano il minuto in corso; solo snapshot che includono realmente tempo trascorso offline riallineano quel riferimento.

Regole identiche in C++ e JavaScript: pasto +4 energia, bagno −3 anche se ripetuto su un cucciolo già pulito, primo brindisi +3, minigioco −8, sonno +1/minuto, veglia −1/12 minuti, limiti 0–100. Le azioni non disponibili non ricevono premi. Il sito mostra la variazione numerica e una spiegazione delle regole.

Test di regressione per sonno e cure frequenti, tick conservato dopo uno snapshot hardware, bagni consecutivi e limiti; suite native C++ con AddressSanitizer/UndefinedBehaviorSanitizer per gioco, tè e memoria. Le tre suite JavaScript passano localmente; test nel runtime Node 22 del container al rilascio. Nessun test di carico multiutente pubblico o audit esterno di sicurezza. Consegna Web Push su telefono reale ancora da verificare.

Sorgenti pubblici costruiti da un elenco esplicito di file, senza credenziali, backup, database, .git o allegati privati. Il repository di lavoro GitHub rimane privato. Backup consistente del database e del codice precedente conservati sul VPS prima della migrazione.

### Conferme di sincronizzazione — revisione 5.0.3

Una cura locale successiva può precedere la conferma della precedente. Il firmware ora riconosce la conferma confrontando il fingerprint dello snapshot canonico con quello della richiesta: aggiorna la revisione di base senza sovrascrivere la nuova azione. Una risposta che contiene uno stato diverso o un conflitto non usa questa scorciatoia. Caso aggiunto al self-test in RAM, oltre alla protezione dalle risposte obsolete.

Prova fisica conclusiva con firmware 5.0.3: adozione dal sito, pappa remota (energia 94), tre bagni locali consecutivi (91 → 88 → 85), riconnessione con stato conservato. Ripristinate poi le partite originali Luna/Coco e rimossi i dati dell’account temporaneo. Log `previews/v5.0.3-online-device-e2e.txt`.

Leggibilità web: testi principali 17–18 px, firma dell’autore 20 px, testi secondari 14–15 px; aumentati contrasto e interlinea. Controllati nel browser il layout desktop 1440×1050, la presentazione mobile a 390 e 320 px e l’accesso al gioco a 320 px. Corretto un taglio nella sezione ESP32; nessun testo o controllo fuori dai bordi nei controlli finali a 320 px.

## Passeggiata a Palermo — v5.1.0

Tre scene stilizzate (Quattro Canti, Teatro Massimo, Cattedrale), sei ordini di visita e due atmosfere. Comandi: sito «Usciamo a Palermo», ESP32 «Gioca → Usciamo a Palermo». Ogni tappa dura almeno otto secondi, con avanzamento esplicito. Parametri applicati una sola volta alla conclusione: felicità +14, energia −6, pappa −5, pulizia −2. Annullare non applica gli effetti della passeggiata; il normale trascorrere del tempo continua. Le tappe intermedie non sono persistenti.

Test C++ con sanitizzatori: tutti i sei percorsi visitano le tre mete, durata minima, doppio completamento, soglie di energia/fame/salute, sonno e morte. Test API: completamento anticipato respinto, annullamento senza premio, isolamento tra account, completamento e ritrasmissione senza duplicati. Regole identiche in C++ e JavaScript. Browser reale a 390×844: adozione locale di un dinosauro Coco, tre tappe e ritorno a casa con parametri salvati; immagini in `output/playwright/` e `linkedin/screenshots/10-passeggiata-palermo.png` (anteprima locale, non fotografia di uno smartphone).

Installazione USB sul vero ESP32 con backup preventivo NVS. Self-test touch in RAM, apertura e annullamento dell’uscita, acquisizione reale dello schermo in `previews/v5.1.0-palermo-device.png`. Il primo tentativo di acquisizione ha avuto un errore di lettura seriale; il secondo, separato dal comando touch, è riuscito. La grafica è stata controllata visivamente. Test riavvio con parametri di entrambi i cuccioli identici prima/dopo in `previews/v5.1.0-restart-check.txt`.

Durante la passeggiata il firmware può ricevere il tempo e lo stato canonico aggiornati: il premio è applicato soltanto al ritorno, allo stato attuale. Una nuova generazione ricevuta dal server interrompe invece l’uscita del cucciolo precedente. Questi casi sono coperti dal self-test; resta valida la politica generale dei conflitti offline (copia online prioritaria, snapshot locale nei backup).

## Leggibilità del recupero durante la nanna — v5.1.1

Segnalazione: energia apparentemente ferma sull’ESP32 anche durante il sonno.
Osservazione sul dispositivo reale con firmware 5.1.0 e server connesso: Coco
è stato messo a nanna dal comando touch; in 126,5 secondi l’età è avanzata di
due minuti e l’energia è passata da 69 a 70 a 71. Nessun blocco del conteggio
riprodotto in questa prova. Log `previews/v5.1.0-sleep-observation.txt`.

La barra era larga 99 pixel: il recupero previsto di un punto al minuto muoveva
il bordo di circa un pixel, senza alcun numero sul display. Ora tutte le barre
mostrano la percentuale e durante la nanna compare il valore dell’energia con
«+1 al minuto». A 100 compare «riposo completo»; la pausa vacanze conserva il
proprio messaggio. Le regole e il formato dei salvataggi non cambiano.

Firmware 5.1.1 compilato e installato via USB dopo backup NVS. Lettura successiva:
Luna e Coco presenti, salvataggio OK, Coco ancora addormentato con energia 72.
Acquisito e controllato il display reale in `previews/v5.1.1-nanna.png`: percentuali
senza sovrapposizioni e messaggio «Nanna: energia 72/100 (+1 al minuto)».

## Splash e Info — ESP32 5.1.2 (12 ottobre 2026)

Compilazione riuscita: 1.444.142 byte di programma su 1.966.080, variabili globali 52.288 byte. Immagine RGB565 di 153.600 byte in flash, nessun nuovo framebuffer completo in RAM. Backup NVS prima del caricamento USB in `backups/nvs-before-splash-5.1.2.bin` (escluso dai sorgenti).

Firmware installato via USB. Riavvio hardware controllato: `SPLASH duration=5000 ms`; profilo selezionato e tutti i parametri riportati di Kiki e Milo conservati identici tra prima e dopo il riavvio. Log `previews/v5.1.2-restart-check.txt`. Non è stata tolta fisicamente l’alimentazione durante la prova.

Self-test UI superato, inclusi ingresso in Info e ritorno al menu toccando la parte alta dello schermo, senza cambiare profilo né cuccioli. Cattura del framebuffer del dispositivo in `previews/v5.1.2-info.png`, controllata visivamente: colori e testi corretti, suggerimento di ritorno leggibile. Copertina riapribile da Menu → Info, senza timeout automatico; il gioco e il collegamento cloud continuano normalmente.
