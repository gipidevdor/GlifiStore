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
| 1000 | narrow | cold_ms | 0.34325 | 0.342167 | 0.076917 | 0.486542 | 0.480708 | 1.0318 | 1.0163 |
| 1000 | narrow | warm_ms | 0.037666 | 0.041125 | 0.029792 | 0.081917 | 0.082708 | 1.06528 | 1.01599 |
| 1000 | narrow | reopen_ms | 0.242417 | 0.236416 | 0.72275 | 0.241958 | 0.247791 | 0.975245 | 0.97646 |
| 1000 | narrow | peak_rss_mib | 7.40625 | 7.29688 | 6.54688 | 7.5625 | 7.65625 | 0.989384 | 0.987755 |
| 1000 | narrow | current_rss_mib | 7.40625 | 7.29688 | 6.54688 | 7.5625 | 7.65625 | 0.989384 | 0.987755 |
| 1000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | broad | cold_ms | 1.58629 | 0.599584 | 0.391584 | 0.741792 | 1.70933 | 0.352341 | 0.433966 |
| 1000 | broad | warm_ms | 1.09942 | 0.2755 | 0.305459 | 0.350042 | 1.16183 | 0.250588 | 0.297781 |
| 1000 | broad | reopen_ms | 0.282458 | 0.316792 | 0.714 | 0.2945 | 0.298375 | 1.12244 | 0.987013 |
| 1000 | broad | peak_rss_mib | 8.42188 | 7.89062 | 6.6875 | 8.15625 | 8.57812 | 0.940631 | 0.95082 |
| 1000 | broad | current_rss_mib | 8.42188 | 7.89062 | 6.6875 | 8.15625 | 8.57812 | 0.940631 | 0.95082 |
| 1000 | broad | disk_write_mib | 0.5 | 0 | 0 | 0 | 0.5 | 0 | 0 |
| 1000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_projected_join | cold_ms | 0.354334 | 0.33725 | 0.078958 | 0.451125 | 0.462584 | 0.951786 | 0.995726 |
| 1000 | narrow_projected_join | warm_ms | 0.037834 | 0.038958 | 0.025916 | 0.057708 | 0.060833 | 1.02521 | 0.987115 |
| 1000 | narrow_projected_join | reopen_ms | 0.258583 | 0.25 | 0.750875 | 0.260417 | 0.276 | 0.966808 | 0.984168 |
| 1000 | narrow_projected_join | peak_rss_mib | 7.32812 | 7.23438 | 6.51562 | 7.46875 | 7.5625 | 0.985075 | 0.987603 |
| 1000 | narrow_projected_join | current_rss_mib | 7.32812 | 7.23438 | 6.51562 | 7.46875 | 7.5625 | 0.985075 | 0.987603 |
| 1000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_ordered_projection | cold_ms | 0.24225 | 0.237625 | 0.045459 | 0.283375 | 0.297 | 0.963707 | 1.00126 |
| 1000 | narrow_ordered_projection | warm_ms | 0.018666 | 0.018625 | 0.014334 | 0.041667 | 0.041291 | 1.0163 | 1.01116 |
| 1000 | narrow_ordered_projection | reopen_ms | 0.250708 | 0.254958 | 0.813084 | 0.255916 | 0.2755 | 0.99142 | 0.956595 |
| 1000 | narrow_ordered_projection | peak_rss_mib | 6.90625 | 6.84375 | 6.5 | 7 | 7.0625 | 0.99095 | 0.99115 |
| 1000 | narrow_ordered_projection | current_rss_mib | 6.90625 | 6.84375 | 6.5 | 7 | 7.0625 | 0.99095 | 0.99115 |
| 1000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | cold_ms | 1.0375 | 1.05279 | 0.085792 | 1.49021 | 1.48646 | 1.03177 | 1.00252 |
| 10000 | narrow | warm_ms | 0.041375 | 0.042167 | 0.032041 | 0.08325 | 0.081583 | 1.02719 | 1.02911 |
| 10000 | narrow | reopen_ms | 0.290625 | 0.2785 | 0.810459 | 0.279041 | 0.283458 | 1.02837 | 1.01736 |
| 10000 | narrow | peak_rss_mib | 7.35938 | 7.34375 | 6.53125 | 7.5625 | 7.64062 | 0.993658 | 0.985743 |
| 10000 | narrow | current_rss_mib | 7.35938 | 7.34375 | 6.53125 | 7.5625 | 7.64062 | 0.993658 | 0.985743 |
| 10000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | broad | cold_ms | 11.1557 | 5.73013 | 3.45754 | 6.78787 | 11.8689 | 0.522915 | 0.579142 |
| 10000 | broad | warm_ms | 9.95758 | 5.18908 | 2.98338 | 5.84796 | 10.6535 | 0.527185 | 0.554342 |
| 10000 | broad | reopen_ms | 0.340541 | 0.301208 | 0.813375 | 0.353041 | 0.35125 | 0.956332 | 1.0051 |
| 10000 | broad | peak_rss_mib | 9.42188 | 8.92188 | 8.20312 | 9.1875 | 9.70312 | 0.946932 | 0.94686 |
| 10000 | broad | current_rss_mib | 9.42188 | 8.92188 | 8.20312 | 9.1875 | 9.70312 | 0.946932 | 0.94686 |
| 10000 | broad | disk_write_mib | 10.2812 | 4.9375 | 0 | 4.9375 | 10.2812 | 0.480243 | 0.480243 |
| 10000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_projected_join | cold_ms | 0.900417 | 0.88175 | 0.073417 | 1.14217 | 1.16158 | 0.979268 | 0.992539 |
| 10000 | narrow_projected_join | warm_ms | 0.036209 | 0.036625 | 0.028875 | 0.060833 | 0.058042 | 1.00342 | 1.03824 |
| 10000 | narrow_projected_join | reopen_ms | 0.240791 | 0.236417 | 0.7045 | 0.238459 | 0.240333 | 0.963321 | 1.00658 |
| 10000 | narrow_projected_join | peak_rss_mib | 7.35938 | 7.28125 | 6.51562 | 7.51562 | 7.5625 | 0.989384 | 0.993802 |
| 10000 | narrow_projected_join | current_rss_mib | 7.35938 | 7.28125 | 6.51562 | 7.51562 | 7.5625 | 0.989384 | 0.993802 |
| 10000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_ordered_projection | cold_ms | 0.840958 | 0.864792 | 0.040708 | 1.05517 | 1.01388 | 1.00069 | 0.980706 |
| 10000 | narrow_ordered_projection | warm_ms | 0.018584 | 0.0195 | 0.017125 | 0.040958 | 0.041542 | 1.00674 | 0.985942 |
| 10000 | narrow_ordered_projection | reopen_ms | 0.2475 | 0.257791 | 0.778667 | 0.25875 | 0.246791 | 0.992431 | 1.00169 |
| 10000 | narrow_ordered_projection | peak_rss_mib | 6.92188 | 6.89062 | 6.5 | 7 | 7.09375 | 0.995485 | 0.986784 |
| 10000 | narrow_ordered_projection | current_rss_mib | 6.92188 | 6.89062 | 6.5 | 7 | 7.09375 | 0.995485 | 0.986784 |
| 10000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow | cold_ms | 7.38017 | 7.40892 | 0.091291 | 10.8729 | 10.1398 | 1.01338 | 0.994337 |
| 100000 | narrow | warm_ms | 0.042917 | 0.042792 | 0.031125 | 0.085833 | 0.084125 | 0.998092 | 1.02331 |
| 100000 | narrow | reopen_ms | 0.284334 | 0.275166 | 0.829208 | 0.2875 | 0.299208 | 1.00809 | 0.9812 |
| 100000 | narrow | peak_rss_mib | 7.4375 | 7.35938 | 6.5625 | 7.60938 | 7.64062 | 0.989496 | 0.99591 |
| 100000 | narrow | current_rss_mib | 7.4375 | 7.35938 | 6.5625 | 7.60938 | 7.64062 | 0.989496 | 0.99591 |
| 100000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | broad | cold_ms | 89.4818 | 48.0829 | 33.3784 | 53.9045 | 90.7027 | 0.532932 | 0.594298 |
| 100000 | broad | warm_ms | 83.103 | 45.2459 | 30.43 | 50.5287 | 91.3686 | 0.54552 | 0.554241 |
| 100000 | broad | reopen_ms | 0.352709 | 0.350208 | 0.844042 | 0.372375 | 0.327292 | 0.992909 | 1.13864 |
| 100000 | broad | peak_rss_mib | 18.5156 | 17.9844 | 20.3906 | 18.3281 | 18.7188 | 0.970514 | 0.979132 |
| 100000 | broad | current_rss_mib | 18.5156 | 17.9844 | 20.3906 | 18.3281 | 18.7188 | 0.970514 | 0.979132 |
| 100000 | broad | disk_write_mib | 105.312 | 49.0938 | 0 | 49.0938 | 105.312 | 0.466172 | 0.466172 |
| 100000 | broad | disk_read_mib | 0 | 0 | 0 | 0.0078125 | 0.0234375 | — | 0.666667 |
| 100000 | narrow_projected_join | cold_ms | 6.72896 | 6.59892 | 0.078834 | 8.31733 | 8.23354 | 0.980674 | 1.01185 |
| 100000 | narrow_projected_join | warm_ms | 0.040208 | 0.039 | 0.02775 | 0.05875 | 0.059875 | 0.968912 | 1.02994 |
| 100000 | narrow_projected_join | reopen_ms | 0.246708 | 0.247 | 0.716459 | 0.250792 | 0.244917 | 0.98193 | 0.994436 |
| 100000 | narrow_projected_join | peak_rss_mib | 7.34375 | 7.34375 | 6.53125 | 7.51562 | 7.54688 | 1 | 0.995859 |
| 100000 | narrow_projected_join | current_rss_mib | 7.34375 | 7.34375 | 6.53125 | 7.51562 | 7.54688 | 1 | 0.995859 |
| 100000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_ordered_projection | cold_ms | 7.28825 | 7.37737 | 0.05125 | 8.74967 | 9.05637 | 1.0101 | 0.974277 |
| 100000 | narrow_ordered_projection | warm_ms | 0.02025 | 0.0205 | 0.016333 | 0.044208 | 0.041291 | 1.01235 | 1.03967 |
| 100000 | narrow_ordered_projection | reopen_ms | 0.261166 | 0.2665 | 0.851292 | 0.284958 | 0.27975 | 1.03515 | 1.03172 |
| 100000 | narrow_ordered_projection | peak_rss_mib | 6.90625 | 6.875 | 6.5 | 7.01562 | 7.0625 | 0.995475 | 0.995565 |
| 100000 | narrow_ordered_projection | current_rss_mib | 6.90625 | 6.875 | 6.5 | 7.01562 | 7.0625 | 0.995475 | 0.995565 |
| 100000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
