# Checked projected dense ranges and independent JOIN pipelines

Three paired fresh read processes for each shape and arm. Fixture setup runs in separate processes.
Each read checks every ordered emitted BIGINT pair against its independent formula.
The first query is the first call on a newly opened owner; the host page cache is not cleared.
Warm latency is the median of seven calls per process, then the median of three process observations.
The narrow window returns 32 rows at varying input coordinates. The broad window returns every source row.
The original broad and narrow shape joins a six-lane derived source to two two-lane dimensions.
The projected JOIN control requires only its original id and bucket lanes. The direct ordered projection selects id and v2.
Peak RSS is measured within the read subprocess. I/O includes query scratch and other attributed writes.
Ratios are medians of the three paired ratios; lower latency, RSS and I/O ratios indicate smaller cost.

| Source rows | Shape | Indicator | Prior delta | Candidate delta | Reference | Candidate consolidated | Prior consolidated | Delta ratio | Consolidated ratio |
| ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1000 | narrow | cold_ms | 0.344958 | 0.350792 | 0.07375 | 0.469417 | 0.517208 | 1.01691 | 0.903488 |
| 1000 | narrow | warm_ms | 0.043834 | 0.038541 | 0.03025 | 0.082291 | 0.196416 | 0.879249 | 0.418963 |
| 1000 | narrow | reopen_ms | 0.232625 | 0.255625 | 0.727875 | 0.256333 | 0.237333 | 1.09887 | 1.03354 |
| 1000 | narrow | peak_rss_mib | 7.39062 | 7.3125 | 6.53125 | 7.57812 | 7.60938 | 0.989429 | 0.995918 |
| 1000 | narrow | current_rss_mib | 7.39062 | 7.3125 | 6.53125 | 7.57812 | 7.60938 | 0.989429 | 0.995918 |
| 1000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | broad | cold_ms | 1.50746 | 1.51179 | 0.414584 | 1.6555 | 1.57696 | 0.963999 | 1.01229 |
| 1000 | broad | warm_ms | 1.06812 | 1.04854 | 0.310292 | 1.15792 | 1.14962 | 0.998303 | 1.0063 |
| 1000 | broad | reopen_ms | 0.310583 | 0.323458 | 0.798084 | 0.308959 | 0.300666 | 1.09284 | 1.01982 |
| 1000 | broad | peak_rss_mib | 8.28125 | 8.34375 | 6.70312 | 8.48438 | 8.54688 | 1.00188 | 0.996344 |
| 1000 | broad | current_rss_mib | 8.28125 | 8.34375 | 6.70312 | 8.48438 | 8.54688 | 1.00188 | 0.996344 |
| 1000 | broad | disk_write_mib | 0.5 | 0.5 | 0 | 0.5 | 0.5 | 1 | 1 |
| 1000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_projected_join | cold_ms | 0.366083 | 0.373083 | 0.086709 | 0.505209 | 0.517542 | 1.00148 | 0.967468 |
| 1000 | narrow_projected_join | warm_ms | 0.04 | 0.036583 | 0.02575 | 0.063542 | 0.136334 | 0.914575 | 0.468819 |
| 1000 | narrow_projected_join | reopen_ms | 0.27275 | 0.276208 | 0.829958 | 0.283208 | 0.276834 | 1.00092 | 1.02302 |
| 1000 | narrow_projected_join | peak_rss_mib | 7.3125 | 7.3125 | 6.53125 | 7.5625 | 7.51562 | 1.00214 | 1.00624 |
| 1000 | narrow_projected_join | current_rss_mib | 7.3125 | 7.3125 | 6.53125 | 7.5625 | 7.51562 | 1.00214 | 1.00624 |
| 1000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_ordered_projection | cold_ms | 0.201833 | 0.207459 | 0.038625 | 0.270834 | 0.261625 | 0.966561 | 1.06152 |
| 1000 | narrow_ordered_projection | warm_ms | 0.080167 | 0.079875 | 0.013042 | 0.041041 | 0.120125 | 0.996358 | 0.343439 |
| 1000 | narrow_ordered_projection | reopen_ms | 0.22775 | 0.238834 | 0.721291 | 0.251375 | 0.247084 | 1.04596 | 1.02993 |
| 1000 | narrow_ordered_projection | peak_rss_mib | 6.82812 | 6.875 | 6.48438 | 7 | 6.95312 | 1.00915 | 1.00674 |
| 1000 | narrow_ordered_projection | current_rss_mib | 6.82812 | 6.875 | 6.48438 | 7 | 6.95312 | 1.00915 | 1.00674 |
| 1000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | cold_ms | 0.964083 | 0.939542 | 0.077208 | 1.3625 | 1.76021 | 0.984096 | 0.762444 |
| 10000 | narrow | warm_ms | 0.045167 | 0.039208 | 0.031 | 0.082042 | 1.39329 | 0.868067 | 0.0587255 |
| 10000 | narrow | reopen_ms | 0.249333 | 0.286625 | 0.743666 | 0.266333 | 0.238083 | 1.06183 | 1.08719 |
| 10000 | narrow | peak_rss_mib | 7.39062 | 7.39062 | 6.5625 | 7.64062 | 7.5625 | 0.995789 | 1.01033 |
| 10000 | narrow | current_rss_mib | 7.39062 | 7.39062 | 6.5625 | 7.64062 | 7.5625 | 0.995789 | 1.01033 |
| 10000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | broad | cold_ms | 10.9889 | 10.4362 | 3.28296 | 11.6329 | 11.6072 | 0.986619 | 1.00383 |
| 10000 | broad | warm_ms | 9.86296 | 9.77112 | 2.90396 | 10.3019 | 10.6267 | 0.974489 | 0.970799 |
| 10000 | broad | reopen_ms | 0.291875 | 0.315375 | 0.789042 | 0.353334 | 0.314209 | 1.08351 | 1.14441 |
| 10000 | broad | peak_rss_mib | 9.45312 | 9.42188 | 8.1875 | 9.65625 | 9.65625 | 0.995041 | 1 |
| 10000 | broad | current_rss_mib | 9.45312 | 9.42188 | 8.1875 | 9.65625 | 9.65625 | 0.995041 | 1 |
| 10000 | broad | disk_write_mib | 10.2812 | 10.2812 | 0 | 10.2812 | 10.2812 | 1 | 1 |
| 10000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_projected_join | cold_ms | 0.982042 | 1.04592 | 0.081542 | 1.37888 | 1.281 | 0.970801 | 1.01155 |
| 10000 | narrow_projected_join | warm_ms | 0.039625 | 0.037417 | 0.029833 | 0.059541 | 0.895167 | 0.929539 | 0.0667375 |
| 10000 | narrow_projected_join | reopen_ms | 0.275666 | 0.283 | 0.8055 | 0.283375 | 0.254375 | 1.0198 | 1.114 |
| 10000 | narrow_projected_join | peak_rss_mib | 7.29688 | 7.34375 | 6.51562 | 7.5625 | 7.4375 | 1.00429 | 1.01681 |
| 10000 | narrow_projected_join | current_rss_mib | 7.29688 | 7.34375 | 6.51562 | 7.5625 | 7.4375 | 1.00429 | 1.01681 |
| 10000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_ordered_projection | cold_ms | 0.875625 | 0.919084 | 0.04525 | 1.24867 | 1.24342 | 1.01331 | 1.01622 |
| 10000 | narrow_ordered_projection | warm_ms | 0.64125 | 0.649958 | 0.017333 | 0.041 | 0.935417 | 1.0101 | 0.043726 |
| 10000 | narrow_ordered_projection | reopen_ms | 0.245625 | 0.264834 | 0.8095 | 0.274625 | 0.274125 | 1.07632 | 1.04346 |
| 10000 | narrow_ordered_projection | peak_rss_mib | 6.79688 | 6.84375 | 6.5 | 7.01562 | 6.92188 | 1.0069 | 1.01354 |
| 10000 | narrow_ordered_projection | current_rss_mib | 6.79688 | 6.84375 | 6.5 | 7.01562 | 6.92188 | 1.0069 | 1.01354 |
| 10000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow | cold_ms | 7.56238 | 7.63325 | 0.094083 | 11.1 | 15.4621 | 1.01691 | 0.719484 |
| 100000 | narrow | warm_ms | 0.045083 | 0.041917 | 0.030791 | 0.082917 | 13.6227 | 0.926966 | 0.00608669 |
| 100000 | narrow | reopen_ms | 0.283792 | 0.287375 | 0.8155 | 0.309583 | 0.294459 | 1.05445 | 1.03254 |
| 100000 | narrow | peak_rss_mib | 7.34375 | 7.35938 | 6.54688 | 7.60938 | 7.59375 | 1.00213 | 1 |
| 100000 | narrow | current_rss_mib | 7.34375 | 7.35938 | 6.54688 | 7.60938 | 7.59375 | 1.00213 | 1 |
| 100000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | broad | cold_ms | 90.0337 | 89.2532 | 33.438 | 95.6372 | 92.1227 | 0.991331 | 1.03815 |
| 100000 | broad | warm_ms | 84.5312 | 83.7009 | 30.1099 | 88.8086 | 92.0441 | 1.00155 | 0.966952 |
| 100000 | broad | reopen_ms | 0.34925 | 0.371208 | 0.81475 | 0.371625 | 0.311959 | 1.07015 | 1.197 |
| 100000 | broad | peak_rss_mib | 18.4688 | 18.4688 | 20.3906 | 18.6875 | 18.6719 | 1 | 1.00084 |
| 100000 | broad | current_rss_mib | 18.4688 | 18.4688 | 20.3906 | 18.6875 | 18.6719 | 1 | 1.00084 |
| 100000 | broad | disk_write_mib | 105.312 | 105.312 | 0 | 105.312 | 105.312 | 1 | 1 |
| 100000 | broad | disk_read_mib | 0.00390625 | 0.00390625 | 0 | 0 | 0.0078125 | — | 0 |
| 100000 | narrow_projected_join | cold_ms | 7.54104 | 7.51092 | 0.09275 | 10.4076 | 10.4529 | 0.990436 | 0.995667 |
| 100000 | narrow_projected_join | warm_ms | 0.04325 | 0.03875 | 0.029875 | 0.062208 | 8.4835 | 0.895954 | 0.00733282 |
| 100000 | narrow_projected_join | reopen_ms | 0.279333 | 0.301334 | 0.856584 | 0.301875 | 0.284542 | 1.02566 | 1.06092 |
| 100000 | narrow_projected_join | peak_rss_mib | 7.34375 | 7.32812 | 6.54688 | 7.54688 | 7.51562 | 0.997872 | 1 |
| 100000 | narrow_projected_join | current_rss_mib | 7.34375 | 7.32812 | 6.54688 | 7.54688 | 7.51562 | 0.997872 | 1 |
| 100000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_ordered_projection | cold_ms | 6.87842 | 6.98496 | 0.04425 | 9.91929 | 9.96412 | 1.01141 | 1.01 |
| 100000 | narrow_ordered_projection | warm_ms | 6.38896 | 6.30783 | 0.014667 | 0.043792 | 9.03058 | 0.987302 | 0.00484231 |
| 100000 | narrow_ordered_projection | reopen_ms | 0.244709 | 0.248583 | 0.709584 | 0.261666 | 0.256375 | 1.01738 | 1.02064 |
| 100000 | narrow_ordered_projection | peak_rss_mib | 6.8125 | 6.84375 | 6.5 | 7.0625 | 6.9375 | 1.00459 | 1.01573 |
| 100000 | narrow_ordered_projection | current_rss_mib | 6.8125 | 6.84375 | 6.5 | 7.0625 | 6.9375 | 1.00459 | 1.01573 |
| 100000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
