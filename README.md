
## Build and verify

Use Linux or WSL with g++, GNU Make, and GNU diff installed.

- A - `make -C A_Performance clean` followed by `make -C A_Performance check`
- B - `make -C B_Idea clean` followed by `make -C B_Idea check`
- C - `make -C C_Idea2 clean` followed by `make -C C_Idea2 check`

Each run writes `result.txt`, `wear-leveling.txt`, and `erase_count.txt` in the selected variant directory. B defaults to the B1 ESN policy. The assignment and final report are in `docs/`.
