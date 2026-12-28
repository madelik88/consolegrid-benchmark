# Validazione eseguita prima della consegna

- Compilazione del nucleo C++ portabile con g++ C++14, ottimizzazione O3, -Wall -Wextra -Werror e pthread: **PASS**.
- Test con UndefinedBehaviorSanitizer (UBSan): **PASS**.
- Moltiplicazione 2×2 con risultato noto; 1 e 4 thread: **PASS**.
- Comparazione elemento per elemento su matrici deterministiche, verifica NaN, calcolo mediana, CPU benchmark e verifica copia memoria: **PASS**.
- File XAML, vcxproj e appxmanifest: XML ben formato.
- Workflow: YAML analizzato sintatticamente; file sorgente e cinque asset PNG verificati.

I test sono stati eseguiti nell'ambiente Linux di sviluppo. Non sono benchmark Xbox. Non è stato disponibile un ambiente SDK Windows con cui compilare UWP/HLSL o firmare l'APPX; il workflow non è stato eseguito. Nessun risultato GPU, FP16 o valore di memoria Xbox è stato inventato.
