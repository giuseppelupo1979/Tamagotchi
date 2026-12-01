# Tamagotchi remoto

Web app mobile servita sotto `/tamagotchi/`, API Express, SQLite e firmware ESP32.
Il dispositivo è l'autorità della partita: il server conserva copie e inoltra comandi;
non fa avanzare un secondo cucciolo indipendente. ESP32 spento: gioco in pausa e
azioni remote disabilitate. ESP32 acceso senza Internet: cure locali e salvataggi
continuano. Riconnesso: invia lo stato attuale, senza importare una copia obsoleta.

## Avvio e abbinamento

1. Sul dispositivo: Menu → Wi-Fi e controllo remoto → Configura / cambia Wi-Fi.
2. Dal telefono collegarsi all'AP e usare nome/password mostrati sul display;
   aprire `http://192.168.4.1`, scegliere una rete a 2,4 GHz e salvarne la password.
   Il portale termina dopo cinque minuti. Le credenziali DeskBuddy sono riutilizzate.
3. Tornare alla rete abituale. Sul dispositivo scegliere genitore o cucciolo 1/2,
   generare il QR, inquadrarlo e dare un nome al telefono.
4. Confermare fisicamente il nuovo telefono sull'ESP32. Il QR scade dopo cinque
   minuti e si usa una volta; la sessione autorizzata dura 90 giorni ed è revocabile.
5. Per notifiche su iPhone aggiungere la web app alla schermata Home e aprirla da lì.
   Occorre sempre il consenso esplicito del browser. Le notifiche non sono garantite
   quando il browser/sistema le blocca, il dispositivo è spento o manca Internet.

## Sincronizzazione e concorrenza

Il dispositivo effettua una richiesta HTTPS circa ogni tre secondi, dopo il tempo
impiegato dalla richiesta precedente. Un task separato evita di bloccare il touch.
Il server indica online uno stato ricevuto negli ultimi 15 secondi. È ammesso un
comando pendente per dispositivo; scade dopo 20 secondi. La web app attende la conferma.

Ogni comando ha un identificatore crescente. L'ESP32 salva insieme effetto, ID e
risultato in NVS a doppia copia: un reinvio non applica nuovamente l'effetto. Una
conferma tardiva risolve anche un comando già segnalato come scaduto. Non ritentare
alla cieca un'azione incerta: controllare lo stato successivo.

Il numero di generazione per cucciolo respinge azioni/reward appartenenti a una
partita precedente. Reset e ripristino lo incrementano. Un minigioco o tè locale
in corso impedisce le cure remote sullo stesso cucciolo; operazioni globali attendono
che l'attività locale finisca. Il risultato remoto viene applicato sullo stato locale
corrente, senza sovrascrivere le cure fatte nel frattempo sul touch.

I minigiochi web verificano durata minima, scadenza, permessi e premio singolo;
il punteggio è limitato a dieci. Non sono un sistema competitivo a prova di cheating.

## Recupero, famiglia e avvisi

Il genitore gestisce entrambi i cuccioli, pausa vacanze, reset, backup, aggiornamenti
e telefoni. Ogni accesso bambino è limitato a un cucciolo anche nelle API. Non sono
richiesti email, nomi reali o account dei bambini. Il server conserva nomi di fantasia,
parametri di gioco, etichette dei telefoni e, se abilitate, iscrizioni push.

Snapshot automatici ogni 15 minuti di connessione, ultimi 192; backup manuale,
esportazione JSON, importazione e ripristino confermato di entrambi i cuccioli.
Per sostituire la scheda: installare e registrare il firmware sulla nuova scheda,
abbinare il telefono genitore, importare il JSON e confermare il ripristino.
Le copie sullo stesso VPS non proteggono dalla perdita completa del VPS: conservare
anche un'esportazione esterna e includere la directory dati nei backup infrastrutturali.

Pausa vacanze persistente: ferma il tempo e i bisogni, sia locale sia remoto.
Avvisi per fame, energia o salute sotto soglia, con fascia silenziosa italiana e
massimo uno per tipo di bisogno, cucciolo e telefono ogni sei ore.

## Installazione server

Node 22 o successivo con `node:sqlite`. `npm ci`, poi `npm test`.
`DATA_DIR=/percorso/privato HOST=127.0.0.1 PORT=8788 node server.mjs`.
In produzione: `docker compose -f compose.yml up -d --build` sulla rete Docker `edge`.
La directory `data` deve essere scrivibile dall'utente 1000, permessi 700.
Caddy inoltra `/tamagotchi/*` al container `tamagotchi:8788` mantenendo il percorso.
Nessuna porta del dispositivo viene esposta su Internet.

`node server.mjs register` genera ID e segreto macchina: salvare l'output in un file
privato, mai nei log condivisi. Via USB a 115200 baud inviare `K <id> <segreto>\n`.
La scheda conserva queste credenziali nel namespace NVS separato `tama-cloud`.
Per manutenzione USB, `W {"ssid":"...","password":"..."}\n` configura una rete
senza incorporarne le credenziali nel firmware. Usare un file privato e non registrare
il contenuto del comando in log condivisi. Il portale rimane il percorso normale.
Il segreto sul server è memorizzato come SHA-256; HTTPS verifica il certificato.
Cookie HttpOnly, Secure, SameSite Strict; mutazioni controllate sull'Origin;
QR monouso + conferma sul dispositivo. VAPID e database restano fuori dal repository.

## OTA

Il genitore avvia l'aggiornamento dalla web app. Distribuire il binario applicativo
Arduino (non il merged/bootloader) in `data/firmware.bin` e il manifest
`data/firmware.json` con `version`, `size`, `sha256`. Pubblicare una coppia coerente
in manutenzione, senza aggiornamenti in corso; conservarne una copia in `releases/`.
Il firmware scarica su HTTPS autenticato, verifica dimensione e SHA-256, scrive nella
partizione inattiva e la seleziona soltanto dopo la validazione ESP-IDF.
L'hash rileva corruzione; l'autenticità dipende da HTTPS e dal controllo del server,
non da una firma offline indipendente.

Il bootloader del core 3.3.11 supporta rollback. La nuova immagine resta in verifica
finché display, memoria e loop funzionano per almeno 15 secondi; un avvio fallito
prima della conferma consente il ritorno alla precedente. Non protegge da errori
logici scoperti dopo la conferma. Le vecchie copie NVS v3 vengono conservate per
un eventuale ritorno manuale, ma non contengono i progressi successivi della v4.

## Test

`npm test`: QR, conferma fisica, permessi, origine, coda, reinvio, ACK tardivo,
attività e generazione, import/export, revoca, offline. Dati temporanei separati.
Test C++ nella directory superiore: simulazione, tè, NVS/migrazione v2/v3/v4.
Il collaudo hardware e browser effettivamente eseguito è registrato in `../COLLAUDO.md`.

## Versione 5: account e partite indipendenti

`/tamagotchi/` è la presentazione pubblica di Giuseppe Lupo; `game.html` ospita gioco e account. Il deploy resta sul VPS Labs (Express/SQLite dietro Caddy); non usa hosting ChatGPT/Sites.

`accounts.mjs` migra il database esistente aggiungendo account, giochi cloud, credenziali dei dispositivi collegati e ricevute di sincronizzazione. I dispositivi esistenti rimangono in modalità `legacy`; nulla converte automaticamente la famiglia in un account pubblico. `game.mjs` replica le regole di `src/Game.h`.

- Registrazione adulta con nickname, password scrypt asincrona con salt casuale, nessuna email. Codice di recupero casuale a 256 bit, conservato soltanto come hash e ruotato dopo l’uso. Recupero revoca le precedenti sessioni account.
- Cookie HttpOnly, Secure in produzione, SameSite strict; controllo Origin per le scritture. 12 tentativi di autenticazione per IP/nickname ogni 15 minuti, 180 richieste API/minuto/IP e massimo 3 derivazioni password concorrenti. Limite operativo 10.000 account, da rivalutare sulla capacità reale; non è una capacità di carico verificata.
- Isolamento account su partita, comandi, attività, backup e credenziali; cancellazione con nuova verifica password. Il nickname non viene reso pubblico.
- Tempo cloud reale anche a browser chiuso, pausa vacanze esplicita. Tick pigro sulle letture/comandi e ogni minuto; numero di minuti limitato come firmware, cuccioli non adottati esclusi.
- Un ESP32 per account; credenziale generata su richiesta e restituita una sola volta, poi solo hash. QR sul dispositivo con conferma fisica mantiene accessi genitore/cucciolo. Revoca hardware non cancella le copie già presenti in flash né revoca automaticamente gli altri telefoni.
- Protocollo v5: revisione di base, fingerprint locale, echo anti-risposta obsoleta, snapshot canonico. Il server accetta un cambiamento solo dalla revisione corrente. Concorrenza, anche causata dal tempo che avanza online: snapshot ESP32 salvato nei backup e stato online prioritario. Le ricevute deduplicano ritrasmissioni di snapshot modificati. Le letture senza modifiche non sono cache permanenti: recuperano lo stato più recente.
- Backup automatici ogni 15 minuti per partite con cuccioli adottati, fino a 192 copie. Eventi conflitto 30 giorni. Il servizio rimane sperimentale: non sono stati eseguiti test di carico pubblico né una revisione esterna di sicurezza.

### Distribuzione pubblica

Il server espone soltanto due download con nomi consentiti, da `/data/downloads/`: `tamagotchi-source.zip` e `tamagotchi-esp32.bin`. `scripts/package_release.py` costruisce lo ZIP con allowlist di sorgenti, test, documentazione e script; esclude dati runtime, credenziali, .git, allegati privati e backup. Il binario pubblico è il solo applicativo per la scheda documentata: prima installazione da sorgente, bootloader e partizioni `min_spiffs` compatibili.

Prima del deploy salvare copia SQLite consistente con `VACUUM INTO`, codice/container precedenti e manifest firmware. Non sostituire la directory persistente `data`. Dopo il deploy eseguire i test con Node 22 del container, controllare health, pagina, registrazione/adozione/recupero/cancellazione e download. Aggiornare anche la scheda nella homepage Labs.

Eseguire `npm test` per prove di account separati, recupero monouso, bidirezionalità del protocollo, conflitti, deduplicazione, revoca, cancellazione e compatibilità legacy. I test usano database temporanei separati.
