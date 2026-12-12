# Benchmark results

Release build. Lookup times are the best of three passes. Route rows are means over 20 seeds.

| Section | Size | Metric | Value | Unit |
| --- | --- | --- | --- | --- |
| lookup | 1000 | avl_ms | 0.050 | ms |
| lookup | 1000 | linear_ms | 0.262 | ms |
| lookup | 1000 | avl_us_each | 0.050 | us |
| lookup | 1000 | linear_us_each | 0.262 | us |
| lookup | 10000 | avl_ms | 0.253 | ms |
| lookup | 10000 | linear_ms | 5.317 | ms |
| lookup | 10000 | avl_us_each | 0.253 | us |
| lookup | 10000 | linear_us_each | 5.317 | us |
| lookup | 100000 | avl_ms | 0.663 | ms |
| lookup | 100000 | linear_ms | 148.786 | ms |
| lookup | 100000 | avl_us_each | 0.663 | us |
| lookup | 100000 | linear_us_each | 148.786 | us |
| dijkstra | 5000 | full_search_ms | 0.736 | ms |
| dispatch | 2000 | dispatch_ms | 19.482 | ms |
| reroute | 2000 | closure_ms | 21.471 | ms |
| route | 5 | nearest_mean | 193.7 | minutes |
| route | 5 | two_opt_mean | 189.3 | minutes |
| route | 5 | saved_percent | 2.27 | percent |
| route | 5 | nearest_order_us | 0.440 | us |
| route | 5 | two_opt_order_us | 0.275 | us |
| route | 5 | extra_order_us | -0.165 | us |
| route | 10 | nearest_mean | 502.7 | minutes |
| route | 10 | two_opt_mean | 462.0 | minutes |
| route | 10 | saved_percent | 8.10 | percent |
| route | 10 | nearest_order_us | 0.750 | us |
| route | 10 | two_opt_order_us | 1.736 | us |
| route | 10 | extra_order_us | 0.986 | us |
| route | 20 | nearest_mean | 979.2 | minutes |
| route | 20 | two_opt_mean | 860.9 | minutes |
| route | 20 | saved_percent | 12.08 | percent |
| route | 20 | nearest_order_us | 1.766 | us |
| route | 20 | two_opt_order_us | 2.436 | us |
| route | 20 | extra_order_us | 0.670 | us |
| route | 50 | nearest_mean | 2434.5 | minutes |
| route | 50 | two_opt_mean | 2138.9 | minutes |
| route | 50 | saved_percent | 12.14 | percent |
| route | 50 | nearest_order_us | 6.287 | us |
| route | 50 | two_opt_order_us | 12.724 | us |
| route | 50 | extra_order_us | 6.437 | us |
