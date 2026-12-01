# Il mio Tamagotchi fatto in casa — Giuseppe Lupo

Firmware ESP32 5.1.2 (portale compatibile 5.1.1): gioco online multiutente e firmware ESP32, nato per i miei figli sul dispositivo prima usato da
DeskBuddy. Ideazione e direzione di Giuseppe Lupo; sviluppo con il supporto di Codex. Due cuccioli indipendenti per account o dispositivo. Regole classiche:
bisogni, crescita, malattia e morte per trascuratezza.

## Copertina di avvio

All’accensione compare per **5 secondi** una copertina con i cuccioli del gioco
(`assets/splash/`). In **Menu → Info** è sempre possibile
rivederla; un tocco torna al menu. La schermata Info riporta anche la versione
del firmware. Non modifica i cuccioli e non sospende la normale sincronizzazione.

## Gioca online, senza hardware

Apri **https://labs.giuseppelupo.net/tamagotchi/**: la pagina di presentazione e il gioco sono ospitati sul server Labs, non su ChatGPT.
Crea un account adulto con nickname e password (minimo 12 caratteri), conserva il codice di recupero, scegli specie e nome per ciascuno dei due cuccioli.
Non serve email; se perdi sia password sia codice di recupero non è possibile recuperare l’accesso.
Le partite sono isolate tra account. Il codice di recupero è monouso: usandolo ne ricevi uno nuovo e vengono revocate le sessioni account precedenti.

Nel gioco online il tempo scorre **anche a browser chiuso e a ESP32 spento**. Pappa, bagno, cure, sonno, minigiochi, tè, adozioni e backup funzionano sul server. Attiva la pausa vacanze se non puoi occupartene.
La versione familiare già installata prima della v5 continua invece a usare il dispositivo come autorità: resta compatibile e separata dagli account online.

## Collega un ESP32 alla partita online

1. Installa firmware 5.1.2 su hardware compatibile e configura il Wi-Fi a 2,4 GHz dal display.
2. Dal tuo account, in **Dal browser alla scrivania**, scegli **Prepara collegamento ESP32**. Salva il file PRIVATO; non aggiungerlo a repository o archivi pubblici.
3. Installa `pyserial` in un ambiente Python, quindi:

```bash
python3 scripts/link_device.py --port /dev/cu.usbserial-2140 --credentials /percorso/tamagotchi-dispositivo-PRIVATO.json --confirm-replace-local-game
```

Sostituisci porta e percorso. Funziona anche con porte Windows `COM3` tramite pyserial.
Il primo scambio conserva lo stato locale nei backup dell’account e carica la partita online sul dispositivo. Puoi collegare un solo ESP32 per account; revocalo dal sito prima di sostituirlo.

Il firmware scambia snapshot versionati circa ogni 3 secondi più la durata della richiesta. Online il server fa avanzare il tempo; l’ESP32 evita il doppio conteggio. Le cure locali vengono caricate se la revisione di partenza è ancora corrente. **In caso di conflitto, compreso un avanzamento del tempo sul server, vince lo stato online e la copia ESP32 rimane ripristinabile nei backup.** Non viene tentata una fusione aritmetica dei parametri. Risposte vecchie non sostituiscono azioni fatte mentre la richiesta era in corso; richieste ritentate sono deduplicate. Il checkpoint di sincronizzazione è conservato in NVS.

Senza rete il dispositivo continua localmente. Dopo un’interruzione durante il primo collegamento o il salvataggio, lo scambio riparte dal checkpoint disponibile: il server conserva eventuali snapshot divergenti. I backup riguardano entrambi i cuccioli; verifica la copia prima di ripristinarla.
Gli ESP32 collegati agli account si aggiornano via USB; il percorso OTA preesistente rimane disponibile per la modalità familiare. Revocare un dispositivo blocca gli scambi ma non cancella i dati già presenti nella sua memoria.

Il download pubblico comprende il sorgente senza credenziali né dati di gioco, anche se il repository GitHub di lavoro resta privato. Guida: https://labs.giuseppelupo.net/tamagotchi/guida.html.

## Adozione, una per ciascun bambino

1. Tocca la scheda **1 Scegli** o **2 Scegli** in alto.
2. Scorri i cuccioli con le frecce, con uno swipe o toccando il personaggio.
3. Premi **Scelgo te!**.
4. Scegli uno dei venti nomi, distribuiti su cinque pagine, e premi **Adotta**.
5. Il nuovo amico arriva con una piccola festa. L'altra scheda resta indipendente.

Dieci specie: **gatto, cagnolino, coniglio, volpe, panda, draghetto, pinguino,
gufetto, dinosauro, axolotl**. Hanno sagome, appendici, colori e dettagli diversi.

Venti nomi: Pip, Luna, Milo, Nina, Leo, Mia, Kiki, Toto, Coco, Stella, Pepe,
Nube, Bobo, Poppy, Mochi, Pixel, Biscotto, Kiwi, Zoe, Nuvola.

Un cucciolo non ancora adottato non invecchia e non ha bisogni. Il profilo
selezionato, la specie sfogliata, la pagina dei nomi e il nome evidenziato
vengono conservati in memoria. L'adozione definitiva parte alla conferma.
La v4 importa automaticamente i cuccioli e tutti i parametri delle v2 e v3,
senza richiedere una nuova adozione.

## Ricominciare con un altro personaggio

Dalla schermata del cucciolo, premi **Menu** in alto a destra, poi
**Ricomincia**. La conferma mostra il nome del cucciolo e spiega che perderà
i progressi. **Annulla** torna al menu senza cambiare nulla; **Ricomincia**
riapre la scelta della specie e del nome, con parametri iniziali.

Il comando funziona anche se il cucciolo è vivo. Agisce soltanto sul profilo
selezionato: l'altro cucciolo conserva nome, specie, età, bisogni e salute.
La scelta di ricominciare viene salvata subito; un riavvio ripropone l'adozione.

## Giocare

- Le due schede in alto cambiano cucciolo. Entrambi continuano a vivere anche
  quando non sono selezionati. `!` segnala fame, malattia o morte.
- **Pappa → La pappa** ripristina la sazietà. Il pasto può diventare mela, zuppa, biscotto
  o carota, con masticazione e reazioni. Quando è pieno, il cucciolo lo mostra.
- **Pappa → Tè all’alba** apre un balcone animato per un momento insieme.
- **Gioca** propone tre minigiochi da 20 secondi: stelle da acchiappare,
  bolle da scoppiare e ostacoli da saltare. Più punti danno più allegria,
  fino a dieci punti utili. Puoi finire prima.
- **Bagno** ripristina la pulizia: bolle, doccetta, paperella o spugna.
- **Nanna / Sveglia** alterna sonno e veglia. Il sonno recupera energia e
  rallenta fame e noia. Coperte, stelline, libro e amaca accompagnano il sonno.
  Il recupero è di **1 punto al minuto**, fino a 100: sul display compaiono
  percentuali accanto alle barre e il valore dell’energia durante la nanna.
  In pausa vacanze i parametri restano fermi anche durante il sonno.
  Va attivato e disattivato manualmente.
- **Cura** offre medicina quando serve e una visita affettuosa quando sta bene.
  Le scene comprendono flacone, cerotto, stetoscopio o bacchetta stellata.
- Tocca il personaggio per coccole, saltelli, cuori e farfalle.
- Dopo la morte, **Un nuovo amico** apre una conferma e una nuova adozione,
  senza cambiare l'altro cucciolo.

Ogni attività principale ha quattro varianti; la scelta esclude l'ultima
variante della stessa attività durante la sessione. Le reazioni spontanee
alternano sguardi, saluti, sbadigli, saltelli e curiosità. Code, orecchie,
ali o branchie e respirazione si muovono con il personaggio. Le espressioni
seguono fame, felicità, salute e sonno. La festa dopo i giochi comprende
coppa, arcobaleno, corona o palloncini.

Grafica vettoriale disegnata sul dispositivo, rendering RGB565 a 16 bit in due fasce da 240×160 pixel,
aggiornamento richiesto circa 22 volte al secondo, senza file grafici esterni.
La fluidità effettiva dipende dal tempo di rendering e trasferimento al display.
Non viene usato audio: l'altoparlante di questa scheda non è stato verificato.

Nessuna pubblicità o acquisto. L’accesso remoto familiare usa un QR monouso e conferma
sul dispositivo, senza richiedere account o nomi reali dei bambini. La modalità online indipendente richiede invece un account adulto. Il server
conserva parametri di gioco, nomi di fantasia e telefoni autorizzati.

## Tè all’alba, sul balcone

Apri **Pappa → Te' all'alba** con un cucciolo sveglio. L'alba della scena è
disponibile a qualsiasi ora, anche senza rete: non occorre aspettare il mattino.

1. **Versa il te'**: la teiera riempie prima la tazza del cucciolo, poi la tua.
2. **Soffia insieme**: il cucciolo soffia e il vapore si piega nella brezza.
3. **Cin cin!**: le tazze si alzano, compare la tua mano e festeggiate insieme;
   poi il cucciolo porta la tazza alla bocca e la tua si avvicina a te.

Il sole sale in circa 24 secondi. Sullo sfondo si muovono uccellini e foglie;
il cucciolo respira, guarda e reagisce. Quattro atmosfere olfattive e frasi
finali alternano menta, pesca, gelsomino e limone, evitando la variante appena
usata. Dopo il brindisi puoi restare a guardare l'alba o fare **Un altro sorso**.
**Casa** torna al cucciolo; le schede in alto cambiano profilo anche durante il rito.

Completare il primo brindisi dà **+8 allegria** e un punto cura, salvati subito
in memoria non volatile. Gli altri sorsi della stessa visita non aggiungono
premi. Il tè non cambia la sazietà: il pasto normale resta disponibile.
Uscire prima della fine non dà il premio. Dopo uno spegnimento si torna alla
schermata del cucciolo con i parametri salvati; la scenetta non viene ripresa
a metà. I dati esistenti vengono migrati al formato v4 senza perdere i progressi.

## Tempi e regole

Tutti i valori sono da 0 a 100. Lo stato iniziale è sazietà 85, allegria 85,
pulizia 95, energia 90, salute 100.

| Bisogno | Sveglio | Addormentato |
|---|---|---|
| Sazietà | −1 ogni 6 minuti | −1 ogni 18 minuti |
| Allegria | −1 ogni 10 minuti | −1 ogni 30 minuti |
| Pulizia | −1 ogni 12 minuti | −1 ogni 12 minuti |
| Energia | −1 ogni 12 minuti | +1 al minuto |

Un pasto dà +22 sazietà, −3 pulizia e +4 energia; il bagno costa 3 energia. Il tè dà +3 energia oltre a +8 allegria. Una partita costa 8 energia e 3 sazietà,
e dà 4 allegria per punto (massimo 40). La medicina dà 25 salute.

Quando sazietà, pulizia o energia raggiungono zero, la salute cala di 2 ogni
3 minuti. Il cucciolo muore a salute zero oppure dopo 180 minuti consecutivi
in condizioni critiche. Curare il bisogno azzera il contatore critico; la
salute recupera lentamente quando i bisogni sono soddisfatti. L'allegria bassa
provoca tristezza, ma da sola non uccide.

Cresce dopo 24 e 72 ore di vita, con tre dimensioni del personaggio. Questa
versione non include morte per vecchiaia o evoluzioni ramificate.
Un cucciolo nello stato iniziale sopravvive a 8 ore di scuola; va comunque
accudito al rientro. Prima di dormire: pappa, bagno e Nanna per entrambi.

## Salvataggi e tempo

Il gioco salva automaticamente nella memoria flash non volatile dell'ESP32,
nel namespace NVS `tamagotchi`. Non servono scheda SD, batteria o Wi-Fi.

- Salvataggio immediato dopo le azioni che modificano i bisogni, dopo una
  partita conclusa, durante le scelte di adozione e al cambio di profilo.
- Salvataggio ogni minuto di vita: i bisogni e l'età cambiano una volta al minuto.
- Memorizzati entrambi i cuccioli (specie, nome, età, cure, bisogni, salute,
  sonno, stato in vita e contatore critico), profilo attivo e scelte in corso.
- Due copie alternate `save4A` e `save4B`, ciascuna con numero di versione e
  checksum. La scrittura viene riletta e verificata prima di considerarla riuscita.
  Al riavvio si usa la copia valida più recente; se l'ultima è incompleta o
  danneggiata resta disponibile quella precedente (che può perdere l'ultima azione).
- Le precedenti copie `saveA`/`saveB` v3 e `state2` v2 vengono importate al primo avvio. I vecchi
  salvataggi restano conservati per il ripristino del firmware precedente.
- In **Menu** sono visibili lo stato della memoria e il pulsante **Salva ora**.
  Se una scrittura fallisce viene segnalato anche nella schermata principale.

**A dispositivo spento il gioco è in pausa.** Alla riaccensione tornano i
parametri salvati e lo stato di sonno. Il tempo NTP non viene più usato per
recuperare le ore di spegnimento; nessun peggioramento per mancanza di corrente.
La frazione di minuto viene conservata all'ultimo salvataggio: uno spegnimento
improvviso può perdere meno di un minuto di tempo non ancora salvato. Le
animazioni e i minigiochi in corso ripartono dalla schermata del cucciolo;
i punti del minigioco vengono applicati soltanto alla sua conclusione.

## Wi-Fi e gioco dal cellulare

La web app è su **https://labs.giuseppelupo.net/tamagotchi/**. Dal dispositivo
apri **Menu → Wi-Fi e controllo remoto**: puoi cambiare rete, scegliere i permessi del
telefono (genitore, cucciolo 1, cucciolo 2), generare il QR e confermare l’accesso.
Per cambiare Wi-Fi, collegati dal telefono alla rete temporanea mostrata sul display,
apri `http://192.168.4.1` e scegli il Wi-Fi domestico a 2,4 GHz. Le credenziali
DeskBuddy già presenti vengono riutilizzate automaticamente.

Il telefono offre cure, tre minigiochi e tè all’alba. Il dispositivo riceve i
comandi, li salva e conferma l’esito. Sincronizza via HTTPS circa ogni tre secondi;
se spento o scollegato, la web app mostra l’ultimo stato e disabilita le cure.
Il gioco locale continua senza Internet e prevale sulle vecchie copie del server.

Cinque funzioni aggiuntive: notifiche configurabili con ore silenziose, pausa
vacanze persistente, backup automatici e import/export, accessi separati per la
famiglia, aggiornamenti OTA verificati con ritorno alla precedente immagine in
caso di avvio fallito. Il ripristino riguarda entrambi i cuccioli; il reset uno solo.
L’adozione dopo un reset si completa sul dispositivo.

Istruzioni d’uso, sicurezza, installazione server e limiti: [cloud/README.md](cloud/README.md).

La retroilluminazione si attenua dopo 2 minuti senza tocchi. Il primo tocco
riaccende lo schermo e non esegue un'azione sul cucciolo.

## Hardware e compilazione

Hardware verificato nella guida DeskBuddy: ESP32-D0WD-V3, flash 4 MB,
display ST7789 240×320, rotazione 2, touch resistivo XPT2046.
Non usare i preset ILI9341 di altre schede CYD.

- TFT: MISO 12, MOSI 13, SCLK 14, CS 15, DC 2, RST −1, BL 21.
- Touch: SCLK 25, MISO 39, MOSI 32, CS 33; IRQ non usato.
- Bus separati: display HSPI (`USE_HSPI_PORT`), touch VSPI. Pin e calibrazione
  rimangono quelli di DeskBuddy; i due controller non riconfigurano lo stesso bus.
- Calibrazione: X 562–3604, Y 544–3720, rotazione 2.
- Core ESP32 3.3.11, TFT_eSPI 2.5.43, XPT2046_Touchscreen 1.4, ArduinoJson 7.4.3, WiFiManager 2.0.17.
- Generatore QR di Richard Moore incluso in `src/PetQRCode.*`, con licenza MIT.
- Profilo `esp32:esp32:esp32`, partizioni `min_spiffs`, upload 115200 baud.

```bash
bash scripts/build.sh
clang++ -std=c++11 -Wall -Wextra -pedantic tests/game_test.cpp -o /tmp/tamagotchi-game-test
/tmp/tamagotchi-game-test
clang++ -std=c++11 -Wall -Wextra -pedantic tests/storage_test.cpp -o /tmp/tamagotchi-storage-test
/tmp/tamagotchi-storage-test
clang++ -std=c++11 -Wall -Wextra -pedantic tests/tea_test.cpp -o /tmp/tamagotchi-tea-test
/tmp/tamagotchi-tea-test
```

L'ambiente Arduino deve avere installato il core indicato. Il progetto
contiene tutti i flag TFT nello script, senza modificare la libreria globale.
Build temporanea in `/tmp/tamagotchi-build`; binari in `build/` esclusa da Git.

Caricamento (sostituire la porta solo se cambia):

```bash
'/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli' upload \
  --fqbn esp32:esp32:esp32 \
  --board-options PartitionScheme=min_spiffs,UploadSpeed=115200 \
  --port /dev/cu.usbserial-2140 --input-dir build .
```

Non scollegare durante il caricamento. Dopo la prima installazione USB, il genitore
può installare i firmware pubblicati sul server tramite OTA dalla web app.

## Diagnostica e collaudo

```bash
python3 scripts/serial_check.py
python3 scripts/serial_check.py --capture /tmp/tamagotchi-screen.ppm
```

Il primo comando legge salute, bisogni, tempo e memoria libera. Il secondo
legge il framebuffer reale via USB, compresso senza perdita con RLE; serve
alla verifica grafica e sospende brevemente l'interazione durante il trasferimento.
Chiudere altri monitor seriali prima di usarli.

Per il collaudo grafico senza modificare i salvataggi:

```bash
python3 scripts/serial_check.py --preview 9,2,2,2100 --capture /tmp/axolotl-bagno.ppm
python3 scripts/capture_gallery.py
```

I quattro parametri sono specie 0–9, attività (0 riposo, 1 pappa, 2 bagno,
3 nanna, 4 cura, 5 coccole, 6 arrivo, 7 festa, 8 pancino pieno), variante 0–3
ed istante in millisecondi. `capture_gallery.py` richiede Pillow, acquisisce
36 immagini reali e produce gallerie e una GIF campionata. Durante questo
collaudo il dispositivo mostra brevemente le anteprime; i progressi non vengono
scritti. Evitare di giocare durante una sessione di acquisizione.

Il collaudo aggiuntivo di Ricomincia, pappa e tè, eseguito su una copia in RAM
senza scrivere i progressi reali, è disponibile con:

```bash
python3 scripts/serial_check.py --self-test
python3 scripts/serial_check.py --screen menu --capture /tmp/menu.ppm
python3 scripts/serial_check.py --screen restart --capture /tmp/conferma.ppm
python3 scripts/serial_check.py --screen food --capture /tmp/pappa.ppm
python3 scripts/serial_check.py --tea-preview 2,5,0,1600 --capture /tmp/te-alba.ppm
```

`--tea-preview` usa specie 0–9, fase 0–6 (attesa, versamento, attesa soffio,
soffio, attesa brindisi, brindisi, conclusione), variante 0–3 e millisecondi
nella fase. L'anteprima non cambia i cuccioli né i salvataggi.

Risultati e limiti del collaudo in `COLLAUDO.md`.

I test nativi verificano indipendenza dei cuccioli, cure, sonno, malattia,
morte, limiti numerici, recupero del tempo, giornata scolastica e una
settimana di crescita con cure regolari.

Da verificare toccando il dispositivo: colori e orientamento fisico, selezione
di entrambi i profili, adozione, cinque pulsanti, precisione dei minigiochi e risveglio
della retroilluminazione. Il framebuffer non certifica il cablaggio del display
o la calibrazione fisica del touch.

## Backup e ripristino DeskBuddy

La cartella privata `backups/`, esclusa da Git, è riservata al dump completo
della flash e al relativo SHA-256. Include anche le impostazioni locali:
non va pubblicata. `scripts/backup_device.py` legge la flash in blocchi e
ricompone il file solo dopo avere completato tutti i blocchi.

Per il dump di riferimento creato in questa sessione, il ripristino integrale è:

```bash
"$HOME/Library/Arduino15/packages/esp32/tools/esptool_py/5.3.1/esptool" \
  --chip esp32 --port /dev/cu.usbserial-2140 --baud 115200 \
  write-flash 0 backups/deskbuddy-original-2026-10-11.bin
```

Il ripristino integrale riporta anche i dati allo stato del backup e rimuove
i progressi Tamagotchi successivi. Per tornare a DeskBuddy conservando gli
altri namespace, ricompilare/caricare i suoi sorgenti seguendo la relativa guida.

La struttura del sorgente è divisa in `Tamagotchi.ino` (avvio), `src/App.cpp`
(schermate, attività, input, salvataggi), `src/Art.h` (dieci creature e disegno)
`src/Game.h` (simulazione dei bisogni) e `src/Storage.h` (formato persistente,
migrazione, checksum e reset isolato, testati anche sul Mac).

Configurazione hardware e calibrazione derivate dal DeskBuddy locale,
basato sul lavoro di LextZip. La licenza MIT originale è conservata in `LICENSE`.

## Passeggiata a Palermo — v5.1.0

Sul sito premi **Usciamo a Palermo**; sul dispositivo apri **Gioca → Usciamo a Palermo**.
Il cucciolo visita Quattro Canti, Teatro Massimo e Cattedrale in sei ordini possibili,
con atmosfere e movimenti variabili. Ogni tappa richiede almeno otto secondi e un
comando per proseguire. Al ritorno: felicità +14, energia −6, pappa −5, pulizia −2,
sempre entro 0–100. Serve un cucciolo vivo e sveglio, energia ≥15, pappa ≥10 e salute ≥25.
L’annullamento non applica questi effetti. Solo il completamento assegna la cura,
una sola volta; l’attività web scade dopo due minuti. I parametri finali usano
salvataggi e sincronizzazione esistenti; la tappa intermedia non viene salvata.
Le scene sono illustrazioni giocose: nessuna geolocalizzazione, mappa o servizio esterno.
