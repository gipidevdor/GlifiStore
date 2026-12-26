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
| 1000 | narrow | cold_ms | 0.404458 | 0.395542 | 0.0835 | 0.543208 | 0.491667 | 0.979324 | 1.04678 |
| 1000 | narrow | warm_ms | 0.042 | 0.045958 | 0.027375 | 0.084792 | 0.084334 | 1.09424 | 1.01472 |
| 1000 | narrow | reopen_ms | 0.29575 | 0.27325 | 0.816917 | 0.277917 | 0.28875 | 0.93141 | 0.949638 |
| 1000 | narrow | peak_rss_mib | 7.42188 | 7.40625 | 6.57812 | 7.64062 | 7.625 | 0.997895 | 1.00615 |
| 1000 | narrow | current_rss_mib | 7.42188 | 7.40625 | 6.57812 | 7.64062 | 7.625 | 0.997895 | 1.00615 |
| 1000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | broad | cold_ms | 1.53158 | 1.44754 | 0.395375 | 1.601 | 1.60508 | 0.916338 | 0.99332 |
| 1000 | broad | warm_ms | 1.07154 | 1.09088 | 0.3115 | 1.16542 | 1.1335 | 1.0103 | 0.995139 |
| 1000 | broad | reopen_ms | 0.313333 | 0.299125 | 0.730959 | 0.294416 | 0.322125 | 0.927263 | 0.904928 |
| 1000 | broad | peak_rss_mib | 8.34375 | 8.375 | 6.73438 | 8.5625 | 8.60938 | 1.00375 | 0.998185 |
| 1000 | broad | current_rss_mib | 8.34375 | 8.375 | 6.73438 | 8.5625 | 8.60938 | 1.00375 | 0.998185 |
| 1000 | broad | disk_write_mib | 0.5 | 0.5 | 0 | 0.5 | 0.5 | 1 | 1 |
| 1000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_projected_join | cold_ms | 0.333208 | 0.356 | 0.0815 | 0.440375 | 0.458209 | 0.982993 | 0.984936 |
| 1000 | narrow_projected_join | warm_ms | 0.037333 | 0.035333 | 0.025959 | 0.059792 | 0.06125 | 0.964724 | 0.974876 |
| 1000 | narrow_projected_join | reopen_ms | 0.279 | 0.267708 | 0.768959 | 0.2825 | 0.287917 | 0.967742 | 0.982922 |
| 1000 | narrow_projected_join | peak_rss_mib | 7.3125 | 7.32812 | 6.54688 | 7.51562 | 7.57812 | 1.00214 | 0.991753 |
| 1000 | narrow_projected_join | current_rss_mib | 7.3125 | 7.32812 | 6.54688 | 7.51562 | 7.57812 | 1.00214 | 0.991753 |
| 1000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_ordered_projection | cold_ms | 0.209208 | 0.241458 | 0.044958 | 0.300625 | 0.306834 | 1.20956 | 0.979764 |
| 1000 | narrow_ordered_projection | warm_ms | 0.078167 | 0.019625 | 0.013 | 0.040792 | 0.040916 | 0.253046 | 0.975115 |
| 1000 | narrow_ordered_projection | reopen_ms | 0.26375 | 0.256916 | 0.852959 | 0.273666 | 0.30175 | 0.974089 | 0.90693 |
| 1000 | narrow_ordered_projection | peak_rss_mib | 6.84375 | 6.90625 | 6.5 | 7.07812 | 7.07812 | 1.00913 | 1 |
| 1000 | narrow_ordered_projection | current_rss_mib | 6.84375 | 6.90625 | 6.5 | 7.07812 | 7.07812 | 1.00913 | 1 |
| 1000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | cold_ms | 0.893583 | 0.911125 | 0.077334 | 1.30417 | 1.32233 | 1.03709 | 0.983584 |
| 10000 | narrow | warm_ms | 0.03825 | 0.041333 | 0.030666 | 0.081708 | 0.082417 | 1.12342 | 1.0277 |
| 10000 | narrow | reopen_ms | 0.243791 | 0.232833 | 0.6975 | 0.2395 | 0.26075 | 0.977776 | 0.935345 |
| 10000 | narrow | peak_rss_mib | 7.3125 | 7.40625 | 6.57812 | 7.64062 | 7.625 | 1.01068 | 1.00205 |
| 10000 | narrow | current_rss_mib | 7.3125 | 7.40625 | 6.57812 | 7.64062 | 7.625 | 1.01068 | 1.00205 |
| 10000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | broad | cold_ms | 10.7517 | 11.0205 | 3.43675 | 11.8488 | 11.6328 | 1.025 | 1.00752 |
| 10000 | broad | warm_ms | 9.87538 | 9.97942 | 2.94608 | 10.6597 | 10.5448 | 1.01054 | 1.00153 |
| 10000 | broad | reopen_ms | 0.306916 | 0.347542 | 0.823708 | 0.348291 | 0.358 | 1.17187 | 0.987751 |
| 10000 | broad | peak_rss_mib | 9.46875 | 9.48438 | 8.21875 | 9.6875 | 9.6875 | 1.00165 | 1.00162 |
| 10000 | broad | current_rss_mib | 9.46875 | 9.48438 | 8.21875 | 9.6875 | 9.6875 | 1.00165 | 1.00162 |
| 10000 | broad | disk_write_mib | 10.2812 | 10.2812 | 0 | 10.2812 | 10.2812 | 1 | 1 |
| 10000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_projected_join | cold_ms | 0.912083 | 0.924292 | 0.075208 | 1.16346 | 1.26933 | 1.00736 | 0.924771 |
| 10000 | narrow_projected_join | warm_ms | 0.040292 | 0.037333 | 0.029291 | 0.059958 | 0.060125 | 0.964478 | 0.995798 |
| 10000 | narrow_projected_join | reopen_ms | 0.259208 | 0.260041 | 0.720625 | 0.244042 | 0.265958 | 0.963248 | 0.954998 |
| 10000 | narrow_projected_join | peak_rss_mib | 7.32812 | 7.32812 | 6.57812 | 7.54688 | 7.59375 | 1.00428 | 0.993827 |
| 10000 | narrow_projected_join | current_rss_mib | 7.32812 | 7.32812 | 6.57812 | 7.54688 | 7.59375 | 1.00428 | 0.993827 |
| 10000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_ordered_projection | cold_ms | 0.846792 | 0.773666 | 0.040834 | 0.960708 | 1.15292 | 1.00021 | 0.835259 |
| 10000 | narrow_ordered_projection | warm_ms | 0.63925 | 0.01925 | 0.016458 | 0.041291 | 0.042042 | 0.0301134 | 0.978894 |
| 10000 | narrow_ordered_projection | reopen_ms | 0.268292 | 0.230042 | 0.733834 | 0.245875 | 0.25625 | 0.974507 | 0.959512 |
| 10000 | narrow_ordered_projection | peak_rss_mib | 6.8125 | 6.9375 | 6.54688 | 7.0625 | 7.09375 | 1.01376 | 0.995595 |
| 10000 | narrow_ordered_projection | current_rss_mib | 6.8125 | 6.9375 | 6.54688 | 7.0625 | 7.09375 | 1.01376 | 0.995595 |
| 10000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow | cold_ms | 7.45662 | 7.46575 | 0.093208 | 11.1452 | 11.0967 | 1.00122 | 1.00114 |
| 100000 | narrow | warm_ms | 0.0435 | 0.04525 | 0.031625 | 0.087959 | 0.084875 | 1.04789 | 1.02775 |
| 100000 | narrow | reopen_ms | 0.301208 | 0.281792 | 0.856958 | 0.297667 | 0.312459 | 0.933046 | 0.952659 |
| 100000 | narrow | peak_rss_mib | 7.34375 | 7.4375 | 6.57812 | 7.65625 | 7.5625 | 1.01062 | 1.0124 |
| 100000 | narrow | current_rss_mib | 7.34375 | 7.4375 | 6.57812 | 7.65625 | 7.5625 | 1.01062 | 1.0124 |
| 100000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | broad | cold_ms | 88.5544 | 84.6436 | 32.1352 | 95.0294 | 91.9109 | 0.98139 | 1.03393 |
| 100000 | broad | warm_ms | 84.1463 | 83.2814 | 30.3983 | 90.5667 | 90.389 | 0.989721 | 0.9964 |
| 100000 | broad | reopen_ms | 0.331542 | 0.314209 | 0.861083 | 0.356125 | 0.339375 | 0.917682 | 1.0895 |
| 100000 | broad | peak_rss_mib | 18.4531 | 18.4844 | 20.4219 | 18.7344 | 18.6875 | 1.00169 | 1.00167 |
| 100000 | broad | current_rss_mib | 18.4531 | 18.4844 | 20.4219 | 18.7344 | 18.6875 | 1.00169 | 1.00167 |
| 100000 | broad | disk_write_mib | 105.312 | 105.312 | 0 | 105.312 | 105.312 | 1 | 1 |
| 100000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0.0351562 | — | 0 |
| 100000 | narrow_projected_join | cold_ms | 7.47233 | 7.40188 | 0.097334 | 9.39133 | 10.5119 | 0.989081 | 0.909578 |
| 100000 | narrow_projected_join | warm_ms | 0.039708 | 0.040333 | 0.029291 | 0.064 | 0.062584 | 0.938894 | 1.02792 |
| 100000 | narrow_projected_join | reopen_ms | 0.297416 | 0.288917 | 0.82325 | 0.298625 | 0.307542 | 0.934997 | 0.9813 |
| 100000 | narrow_projected_join | peak_rss_mib | 7.3125 | 7.3125 | 6.5625 | 7.5625 | 7.5625 | 1.00214 | 1.00207 |
| 100000 | narrow_projected_join | current_rss_mib | 7.3125 | 7.3125 | 6.5625 | 7.5625 | 7.5625 | 1.00214 | 1.00207 |
| 100000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_ordered_projection | cold_ms | 7.55354 | 7.31108 | 0.051542 | 9.07679 | 10.7452 | 0.969435 | 0.844733 |
| 100000 | narrow_ordered_projection | warm_ms | 6.21817 | 0.020625 | 0.016292 | 0.044708 | 0.0445 | 0.00332787 | 1.00467 |
| 100000 | narrow_ordered_projection | reopen_ms | 0.27725 | 0.279958 | 0.866666 | 0.298625 | 0.29975 | 0.980913 | 0.996247 |
| 100000 | narrow_ordered_projection | peak_rss_mib | 6.8125 | 6.9375 | 6.53125 | 7.07812 | 7.04688 | 1.01602 | 1.00665 |
| 100000 | narrow_ordered_projection | current_rss_mib | 6.8125 | 6.9375 | 6.53125 | 7.07812 | 7.04688 | 1.01602 | 1.00665 |
| 100000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
