# Independent dense JOIN pipeline

Three paired fresh read processes for each shape and arm. Fixture setup runs in separate processes.
Each read checks every ordered emitted BIGINT pair against its independent formula.
The first query is the first call on a newly opened owner; the host page cache is not cleared.
Warm latency is the median of seven calls per process, then the median of three process observations.
The narrow window returns 32 rows at varying input coordinates. The broad window returns every source row.
The six-lane derived input is joined to two two-lane dimensions. The final result projects two lanes.
Peak RSS is measured within the read subprocess. I/O includes query scratch and other attributed writes.
Ratios are medians of the three paired ratios; lower latency, RSS and I/O ratios indicate smaller cost.

| Source rows | Shape | Indicator | Prior delta | Candidate delta | Reference | Candidate consolidated | Prior consolidated | Delta ratio | Consolidated ratio |
| ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1000 | narrow | cold_ms | 0.336959 | 0.3305 | 0.076875 | 0.514667 | 0.514417 | 1.0253 | 1.001 |
| 1000 | narrow | warm_ms | 0.043 | 0.041834 | 0.027625 | 0.200542 | 0.198125 | 0.954442 | 1.0122 |
| 1000 | narrow | reopen_ms | 0.232917 | 0.230791 | 0.682458 | 0.231958 | 0.226083 | 1.02573 | 1.02565 |
| 1000 | narrow | peak_rss_mib | 7.29688 | 7.375 | 6.54688 | 7.60938 | 7.60938 | 1.00428 | 1.00205 |
| 1000 | narrow | current_rss_mib | 7.29688 | 7.375 | 6.54688 | 7.60938 | 7.60938 | 1.00428 | 1.00205 |
| 1000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | broad | cold_ms | 1.54696 | 1.52921 | 0.413708 | 1.72421 | 1.68921 | 0.988526 | 0.992992 |
| 1000 | broad | warm_ms | 1.11413 | 1.11275 | 0.313375 | 1.19396 | 1.19783 | 1.00138 | 1.01142 |
| 1000 | broad | reopen_ms | 0.316208 | 0.315875 | 0.765292 | 0.330041 | 0.306791 | 1.06312 | 1.01773 |
| 1000 | broad | peak_rss_mib | 8.23438 | 8.3125 | 6.70312 | 8.54688 | 8.46875 | 1.00762 | 1.00923 |
| 1000 | broad | current_rss_mib | 8.23438 | 8.3125 | 6.70312 | 8.54688 | 8.46875 | 1.00762 | 1.00923 |
| 1000 | broad | disk_write_mib | 0.5 | 0.5 | 0 | 0.5 | 0.5 | 1 | 1 |
| 1000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | cold_ms | 0.90925 | 0.931666 | 0.076417 | 1.75246 | 1.74275 | 0.999727 | 0.98503 |
| 10000 | narrow | warm_ms | 0.041792 | 0.041875 | 0.030625 | 1.38492 | 1.39975 | 1.00199 | 0.993632 |
| 10000 | narrow | reopen_ms | 0.226917 | 0.237792 | 0.678292 | 0.247625 | 0.256292 | 1.02305 | 0.950904 |
| 10000 | narrow | peak_rss_mib | 7.29688 | 7.375 | 6.54688 | 7.60938 | 7.60938 | 1.00858 | 1 |
| 10000 | narrow | current_rss_mib | 7.29688 | 7.375 | 6.54688 | 7.60938 | 7.60938 | 1.00858 | 1 |
| 10000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | broad | cold_ms | 14.0256 | 10.8328 | 3.38662 | 11.2733 | 14.4658 | 0.779193 | 0.82066 |
| 10000 | broad | warm_ms | 13.0983 | 10.0331 | 2.93042 | 10.5653 | 13.7674 | 0.769338 | 0.781592 |
| 10000 | broad | reopen_ms | 0.293625 | 0.31575 | 0.795417 | 0.321333 | 0.30475 | 1.07535 | 1.04744 |
| 10000 | broad | peak_rss_mib | 9.42188 | 9.42188 | 8.1875 | 9.60938 | 9.64062 | 0.996683 | 0.996759 |
| 10000 | broad | current_rss_mib | 9.42188 | 9.42188 | 8.1875 | 9.60938 | 9.64062 | 0.996683 | 0.996759 |
| 10000 | broad | disk_write_mib | 20.0938 | 10.2812 | 0 | 10.2812 | 20.0938 | 0.511664 | 0.511664 |
| 10000 | broad | disk_read_mib | 0.00390625 | 0 | 0 | 0 | 0.0078125 | — | — |
| 100000 | narrow | cold_ms | 6.77371 | 6.59371 | 0.085875 | 14.5875 | 14.4633 | 0.973427 | 0.984005 |
| 100000 | narrow | warm_ms | 0.044291 | 0.042583 | 0.030292 | 13.5495 | 13.5496 | 0.948274 | 1.0014 |
| 100000 | narrow | reopen_ms | 0.296917 | 0.285292 | 0.782208 | 0.291541 | 0.272667 | 0.919732 | 1.06922 |
| 100000 | narrow | peak_rss_mib | 7.375 | 7.35938 | 6.57812 | 7.5625 | 7.59375 | 0.997881 | 0.995885 |
| 100000 | narrow | current_rss_mib | 7.375 | 7.35938 | 6.57812 | 7.5625 | 7.59375 | 0.997881 | 0.995885 |
| 100000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | broad | cold_ms | 116.509 | 88.5243 | 31.5304 | 93.9633 | 123.432 | 0.769094 | 0.761258 |
| 100000 | broad | warm_ms | 112.357 | 83.9024 | 30.313 | 89.4176 | 117.917 | 0.746211 | 0.76571 |
| 100000 | broad | reopen_ms | 0.313625 | 0.347167 | 0.72075 | 0.35475 | 0.333875 | 0.982463 | 1.09853 |
| 100000 | broad | peak_rss_mib | 18.6406 | 18.4688 | 20.375 | 18.6406 | 18.8594 | 0.99078 | 0.988401 |
| 100000 | broad | current_rss_mib | 18.6406 | 18.4688 | 20.375 | 18.6406 | 18.8594 | 0.99078 | 0.988401 |
| 100000 | broad | disk_write_mib | 203.312 | 105.312 | 0 | 105.312 | 203.312 | 0.517983 | 0.517983 |
| 100000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
