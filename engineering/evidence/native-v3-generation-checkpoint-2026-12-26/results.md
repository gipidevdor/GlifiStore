# V3 · Contesa fra client e ricerca negativa su una chiave composta

I 60 processi del carico misto coprono quattro profili, con un writer e gli
altri client in lettura. I 36 processi delle chiavi composte coprono quattro
dimensioni da mille a un milione di righe. Ogni cella indica la mediana delle
tre prove. Per il rapporto calcolo prima il quoziente in ciascuna coppia.
L’intervallo comprende minimo e massimo dei tre rapporti osservati.

[Prove di concorrenza](system-results.md) · [Chiavi composte](pair-results.md) · [Verifiche](README.md)

| Scenario | Prior | Candidate | SQL reference | Paired candidate/prior | Observed paired range |
| --- | ---: | ---: | ---: | ---: | ---: |
| 10,000 rows, 2 clients, consolidated writes/s | 192.1825 | 187.5764 | 253.8131 | 0.971 | 0.958–1.011 |
| 10,000 rows, 2 clients, consolidated read P50 (µs) | 25.2085 | 25.6255 | 4.7500 | 0.989 | 0.830–1.017 |
| 10,000 rows, 2 clients, consolidated write P95 (ms) | 14.1375 | 15.0272 | 4.1468 | 1.002 | 0.989–1.076 |
| 10,000 rows, 2 clients, consolidated peak RSS (MiB) | 10.4062 | 10.3750 | 6.9688 | 0.994 | 0.993–1.018 |
| 10,000 rows, 2 clients, delta writes/s | 204.8712 | 179.4239 | 253.8131 | 0.883 | 0.876–0.929 |
| 10,000 rows, 2 clients, delta read P50 (µs) | 13.0210 | 14.6870 | 4.7500 | 1.168 | 1.128–1.230 |
| 10,000 rows, 2 clients, delta write P95 (ms) | 14.8518 | 14.9977 | 4.1468 | 1.070 | 0.952–1.074 |
| 10,000 rows, 2 clients, delta peak RSS (MiB) | 10.0156 | 10.0156 | 6.9688 | 1.000 | 1.000–1.000 |
| 10,000 rows, 4 clients, consolidated writes/s | 197.0642 | 194.4058 | 248.8047 | 1.018 | 0.969–1.060 |
| 10,000 rows, 4 clients, consolidated read P50 (µs) | 30.7500 | 22.3540 | 7.8745 | 0.837 | 0.720–0.984 |
| 10,000 rows, 4 clients, consolidated write P95 (ms) | 14.8903 | 14.0115 | 4.0525 | 0.996 | 0.890–1.001 |
| 10,000 rows, 4 clients, consolidated peak RSS (MiB) | 10.8281 | 10.7500 | 7.2188 | 0.993 | 0.990–0.993 |
| 10,000 rows, 4 clients, delta writes/s | 188.4948 | 194.6947 | 248.8047 | 1.041 | 1.021–1.043 |
| 10,000 rows, 4 clients, delta read P50 (µs) | 15.3755 | 15.6250 | 7.8745 | 1.016 | 0.830–1.176 |
| 10,000 rows, 4 clients, delta write P95 (ms) | 14.9963 | 15.0414 | 4.0525 | 1.004 | 0.987–1.063 |
| 10,000 rows, 4 clients, delta peak RSS (MiB) | 10.2188 | 10.1719 | 7.2188 | 0.997 | 0.986–0.998 |
| 10,000 rows, 8 clients, consolidated writes/s | 178.2530 | 179.1222 | 253.5700 | 1.005 | 0.857–1.116 |
| 10,000 rows, 8 clients, consolidated read P99 (µs) | 475.1250 | 284.3330 | 135.2090 | 0.587 | 0.567–0.630 |
| 10,000 rows, 8 clients, consolidated read P50 (µs) | 29.5830 | 31.4790 | 14.4160 | 1.064 | 0.940–1.295 |
| 10,000 rows, 8 clients, consolidated write P95 (ms) | 15.9510 | 14.9688 | 4.0366 | 0.938 | 0.872–1.062 |
| 10,000 rows, 8 clients, consolidated peak RSS (MiB) | 11.9219 | 12.0469 | 7.7656 | 1.010 | 1.001–1.013 |
| 10,000 rows, 8 clients, delta writes/s | 177.8774 | 190.8232 | 253.5700 | 1.059 | 1.008–1.178 |
| 10,000 rows, 8 clients, delta read P99 (µs) | 402.5000 | 174.9580 | 135.2090 | 0.454 | 0.419–0.482 |
| 10,000 rows, 8 clients, delta read P50 (µs) | 23.5410 | 21.8335 | 14.4160 | 0.919 | 0.608–0.927 |
| 10,000 rows, 8 clients, delta write P95 (ms) | 15.9612 | 14.9717 | 4.0366 | 0.936 | 0.935–0.997 |
| 10,000 rows, 8 clients, delta peak RSS (MiB) | 10.7969 | 10.8906 | 7.7656 | 1.006 | 0.994–1.010 |
| 1,000 rows, 2 clients, consolidated writes/s | 170.1162 | 177.5109 | 253.3493 | 1.043 | 0.958–1.103 |
| 1,000 rows, 2 clients, consolidated read P99 (µs) | 122.5840 | 86.6250 | 12.5000 | 0.707 | 0.649–0.788 |
| 1,000 rows, 2 clients, consolidated read P50 (µs) | 23.0835 | 23.0205 | 5.0420 | 0.921 | 0.886–1.060 |
| 1,000 rows, 2 clients, consolidated write P95 (ms) | 16.0055 | 15.9691 | 4.0230 | 0.996 | 0.991–0.998 |
| 1,000 rows, 2 clients, consolidated peak RSS (MiB) | 9.2812 | 9.2969 | 6.8594 | 1.002 | 0.995–1.007 |
| 1,000 rows, 2 clients, delta writes/s | 170.1733 | 178.9687 | 253.3493 | 1.052 | 0.981–1.086 |
| 1,000 rows, 2 clients, delta read P99 (µs) | 81.4580 | 43.4160 | 12.5000 | 0.533 | 0.294–0.666 |
| 1,000 rows, 2 clients, delta read P50 (µs) | 12.4170 | 13.9590 | 5.0420 | 1.139 | 0.899–1.207 |
| 1,000 rows, 2 clients, delta write P95 (ms) | 16.0037 | 15.9057 | 4.0230 | 0.993 | 0.942–0.999 |
| 1,000 rows, 2 clients, delta peak RSS (MiB) | 8.9688 | 8.8906 | 6.8594 | 0.991 | 0.990–0.998 |

| Scenario | Prior | Candidate | SQL reference | Paired candidate/prior | Observed paired range |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1,000 rows, first miss (ms) | 0.0777 | 0.0785 | 0.0061 | 1.010 | 0.949–1.028 |
| 1,000 rows, later miss (µs) | 1.7080 | 1.8330 | 5.7500 | 1.025 | 1.000–1.073 |
| 1,000 rows, update prepare (ms) | 0.2479 | 0.2514 | 0.0200 | 1.014 | 0.991–1.042 |
| 1,000 rows, update durable (ms) | 10.9399 | 14.6253 | 10.9174 | 0.946 | 0.885–1.365 |
| 1,000 rows, peak rss (MiB) | 8.6875 | 8.6406 | 7.0469 | 0.995 | 0.991–0.995 |
| 10,000 rows, first miss (ms) | 0.4537 | 0.4430 | 0.0055 | 0.976 | 0.946–0.996 |
| 10,000 rows, later miss (µs) | 1.5840 | 1.5840 | 5.0000 | 1.000 | 0.977–1.028 |
| 10,000 rows, update prepare (ms) | 0.8238 | 0.8383 | 0.0157 | 1.018 | 1.007–1.019 |
| 10,000 rows, update durable (ms) | 10.8298 | 11.7672 | 11.1445 | 1.082 | 0.794–1.497 |
| 10,000 rows, peak rss (MiB) | 10.5156 | 10.5000 | 7.4219 | 0.999 | 0.999–0.999 |
| 100,000 rows, first miss (ms) | 4.3674 | 4.3363 | 0.0080 | 0.996 | 0.983–0.996 |
| 100,000 rows, later miss (µs) | 1.9160 | 1.6660 | 4.9590 | 0.870 | 0.519–0.975 |
| 100,000 rows, update prepare (ms) | 7.3649 | 7.3820 | 0.0195 | 1.001 | 0.992–1.034 |
| 100,000 rows, update durable (ms) | 15.3152 | 15.8032 | 10.9951 | 1.001 | 0.900–1.073 |
| 100,000 rows, peak rss (MiB) | 14.3125 | 14.3594 | 9.4688 | 1.003 | 1.000–1.005 |
| 1,000,000 rows, first miss (ms) | 46.7760 | 46.6217 | 0.0057 | 0.997 | 0.992–1.000 |
| 1,000,000 rows, later miss (µs) | 2.0000 | 1.9580 | 4.9580 | 0.916 | 0.102–0.979 |
| 1,000,000 rows, update prepare (ms) | 78.6510 | 77.0220 | 0.0248 | 0.980 | 0.979–0.989 |
| 1,000,000 rows, update durable (ms) | 16.8096 | 15.9036 | 11.8745 | 0.941 | 0.890–1.129 |
| 1,000,000 rows, peak rss (MiB) | 14.4062 | 14.3750 | 9.4844 | 0.999 | 0.997–0.999 |
