# Protocollo e interpretazione

## Obiettivi e disegno

L'unità sperimentale è l'app UWP in primo piano su Xbox Series X, installata tramite Device Portal senza debugger. Le prestazioni teoriche della console NON sono obiettivi attesi del software.

- Registrare data, modello, versione OS/Dev Mode e condizioni della prova (foreground, altre app).
- Mantenere ventilazione normale della console; non eseguire stress test prolungati.
- Eseguire tre sessioni indipendenti e confrontare le mediane.
- Conservare tutte le righe PASS/FAIL/SKIP e l'identificazione dell'adattatore.
- Se il device GPU viene creato ma non è riconosciuto da DXGI, descrivere le misure come riferite ad adattatore non confermato. Nessun fallback WARP intenzionale; un adattatore software identificato viene escluso.
- L'assenza di supporto a una query non prova assenza di supporto dell'hardware; potrebbe dipendere dal sandbox o driver.

## Misure riproducibili

CPU: matrici 512×512 con dati FP32 deterministici rappresentabili esattamente; baseline a thread singolo, quindi 2 e 4 thread. Una baseline e tre misurazioni per configurazione. Il transpose e il costo dei thread sono inclusi; correttezza dopo il timer. GFLOP/s = 2N³ / secondi / 10⁹ (convenzione per GEMM). Il checksum serve da indicatore aggiuntivo; il controllo software confronta tutti gli elementi. È un microbenchmark non BLAS ottimizzato.

Memoria: leggere budget e uso dichiarati da MemoryManager; toccare un blocco limitato a min(64 MiB, budget residuo/8) senza cercare l'OOM; la memoria viene poi rilasciata. Il test memcpy trasferisce 4–32 MiB per buffer, mediana di sette copie, 2 × byte / secondi / 10⁹ come traffico logico di lettura+scrittura. I dati possono essere in cache: non è la banda DRAM di targa.

GPU: input in UPLOAD, copia in DEFAULT e transizione a SRV. Output in DEFAULT con UAV. Root signature v1.0, SRV/UAV per structured buffer senza contatori, una costante N. Direct command queue, fence e timeout 15 s. Shader offline cs_5_1 (non compilazione a runtime). Per kernel: un warm-up escluso, cinque dispatch, mediana. Se le query timestamp sono disponibili riportiamo mediana del tempo GPU (dispatch + UAV barrier), altrimenti solo wall time: submit + signal + fence wait (include overhead host ed eventuale resolve). Inizializzazione, trasferimenti host e readback esclusi. Confronto di tutti gli output a tolleranza assoluta 0.001, rifiuto NaN/Inf. Il test vector_add usa 1 Mi elementi, tre accessi logici FP32 per elemento, quindi 12 × elementi / tempo; caching e scheduling influenzano il dato. Non è banda fisica GDDR6. GPU e CPU non includono gli stessi overhead.

## Stato della validazione

| Componente | Stato |
|---|---|
| C++ core portabile | test eseguiti su Linux; inclusi risultato 2×2 noto, test multithread, NaN, mediana, CPU e copia |
| XML progetto/manifest/XAML e YAML | controllo sintattico in locale, non validazione SDK |
| UI UWP e WinRT MemoryManager | implementati, compilazione Windows da verificare |
| FXC cs_5_1 e D3D12 | implementati, non compilati/eseguiti |
| D3D11/12 probe, SM6.0, native FP16 | implementati, capacità reali ignote |
| Firma e APPX + dipendenze | pipeline predisposta, non eseguita |
| Installazione/benchmark Xbox | ancora da eseguire |
| FP16 throughput, DirectML, ONNX, LLM e calcolo distribuito | non implementati |

## Prossime decisioni
- Se D3D12 e convalida passano, valutare dimensioni diverse e batching, poi un kernel GEMV quantizzato con verifica numerica.
- Se D3D12 fallisce ma D3D11 passa, sviluppare backend D3D11 compute separato.
- Se budget e throughput sono limitati, usare Xbox per task indipendenti (embedding piccoli / calcolo parallelo), non promettere un modello 8B.
- Non simulare risultati Xbox da valori teorici. Per un confronto Mac successivo, utilizzare stesso algoritmo, precisione, dimensioni e metodologia, poi distinguere GPU-kernel e end-to-end.
