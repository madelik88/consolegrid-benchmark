# ConsoleGrid Benchmark — guida MacBook → Xbox Series X

## 1. Preparare GitHub dal Mac
1. Estrai lo ZIP sorgente. Apri **GitHub Desktop**.
2. Crea un repository chiamato `consolegrid-benchmark`, scegliendo una cartella vuota; **privato** va benissimo per la prima prova. Evita README/licenza aggiuntivi.
3. Copia nella cartella del repository **il contenuto** della cartella ConsoleGrid-Benchmark-v0.10.0, non la cartella contenitore. Per copiare i file nascosti dal Finder usa Command + Shift + punto: devono esserci `.github/workflows/build.yml` e `.gitignore`.
4. In GitHub Desktop esegui Commit to main, quindi Publish repository (o Push origin se è già pubblicato).
5. Apri il repository su GitHub e clicca **Actions**. Se richiesto abilita i workflow solo se riconosci il nostro codice.
6. Seleziona **Build signed Xbox UWP APPX → Run workflow → main → Run workflow**. Il primo push su main/master dovrebbe già aver avviato una build: evita un doppione.
7. Attendi che entrambi i job finiscano con esito verde. La prima compilazione può richiedere diversi minuti. GitHub applica i propri limiti/minuti ai runner, soprattutto nei repository privati.
8. Apri l'esecuzione completata e, in Artifacts, scarica **ConsoleGrid-Xbox-x64-v0.10.0-preview**. Decomprimi lo ZIP dell'artifact.

Se la build è rossa, NON tentare installazioni: clicca il job fallito e copia le prime righe dell'errore effettivo (non solo exit code). Se disponibile scarica Windows-build-diagnostics. Non caricare log pubblicamente senza controllare eventuali dati privati.

## 2. File attesi dopo una build riuscita

- `ConsoleGrid_Benchmark_0.10.0_x64.appx`: app firmata.
- `ConsoleGrid_Development.cer`: certificato pubblico di sviluppo, non le credenziali Xbox e non il certificato HTTPS del portale.
- `Dependencies/`: eventuale pacchetto Microsoft VCLibs x64 Retail richiesto.
- `SHA256SUMS.txt`: hash SHA-256 dei file consegnati.
- Questa guida.

Non rinominare internamente né decomprimere/ricomprimere l'APPX. Facoltativo: nella cartella dell'artifact, Terminale Mac: `shasum -a 256 -c SHA256SUMS.txt`. Non installare pacchetti o certificati provenienti da altri repository sconosciuti.

## 3. Installare su Xbox Device Portal
Prerequisito già completato da Rossano: Dev Mode attiva e Device Portal accessibile dal Mac sulla stessa LAN.

1. Accendi la Xbox in Developer Mode.
2. Apri nel browser l'indirizzo HTTPS mostrato in Dev Home / Remote Access (non condividere IP/credenziali pubblicamente).
3. Seleziona **Home → My games & apps → Add** (oppure il pulsante di installazione equivalente, dipende dalla versione del portale).
4. In **App package**, scegli il file `ConsoleGrid_Benchmark_0.10.0_x64.appx`.
5. In **Dependencies**, aggiungi l'eventuale APPX VCLibs x64 Retail fornito, non un file x86, ARM o Debug.
6. Se l'interfaccia offre esplicitamente un campo per il certificato di firma, usa `ConsoleGrid_Development.cer` della stessa build. Non importare questo CER nel portale TLS o nel trust store del Mac: non risolverebbe la fiducia del pacchetto sulla Xbox.
7. Premi Start/Install/Deploy e attendi l'esito. In caso di errore conserva messaggio e HRESULT esatti.
8. In My games & apps seleziona ConsoleGrid Benchmark e Launch, oppure avvialo da Dev Home sulla TV.

Questa è una procedura prevista di sideload, non ancora provata con questo pacchetto sulla tua console. Se la console rifiuta il certificato non aggirare i controlli: invia il codice errore e verificheremo la procedura di firma/deployment supportata. Un certificato diverso viene creato per ogni build: se reinstallando la stessa versione compare un conflitto, prima esporta eventuali report, poi disinstalla SOLO ConsoleGrid Benchmark e riprova. La disinstallazione cancella i suoi dati locali.

## 4. Eseguire il benchmark
1. Mantieni la console in primo piano e non avviare altri giochi.
2. Sul Mac apri **Performance** (contatori CPU, GPU SraKmd_arden e memoria).
3. Sulla TV seleziona **Run benchmark** con il controller e premi A.
4. Aspetta finché appare il report completo (anche se il portale mostra picchi brevi).
5. Fai uno screenshot del report: i valori PASS/FAIL e gli HRESULT sono essenziali.
6. In Device Portal → File explorer cerca il pacchetto ConsoleGrid e la cartella LocalState. Se il portale consente l'accesso, scarica `benchmark-report.txt`. In alternativa fotografa il report a schermo.
7. Facoltativo: ripeti tre volte, con app in primo piano e condizioni simili. Conserva ogni report perché quello locale viene sovrascritto.

## 5. Errori frequenti
- **Build Windows fallita**: manda il log. Il progetto è una v0.1 non ancora compilata su Windows.
- **Dipendenza mancante**: verifica l'APPX VCLibs x64 Retail prodotto dalla stessa build.
- **Installazione rifiutata**: annota l'HRESULT; potrebbe riguardare firma, identità, versione OS o dipendenze.
- **Avvio ok, GPU FAIL**: è già un risultato utile. Salva il report; non tentare di forzare l'accesso GDK.
- **Low budget / Test skipped**: chiudi altre app di sviluppo, torna al foreground, riprova. Non aumentare indiscriminatamente il carico.
- **GPU wait timeout**: interrompi e riavvia l'app, conserva il messaggio. Non fare ulteriori test GPU finché non abbiamo analizzato l'errore.

## 6. Cosa non serve
Non serve Windows sul Mac, account Xbox Live di test, jailbreak, password per il progetto, accesso al router da Internet o modificare la console. L'app non avvia un server e non comunica in rete.

