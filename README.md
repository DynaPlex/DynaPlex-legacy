# DynaPlex (legacy)

**Frozen archive of the original open-source DynaPlex — a C++20 library
for solving Markov Decision Problems in Supply Chain, Logistics and
Manufacturing.**

This library has been superseded by the new, rewritten DynaPlex:
Python-first modelling on a fast multi-threaded engine, installable with
`pip install dynaplex`. For the current library, its documentation, issue
tracker and discussions, see
[DynaPlex/DynaPlex](https://github.com/DynaPlex/DynaPlex).

This archive preserves the complete history of the original library: the
final `master` plus the research branches `dual_sourcing_am`,
`dynamic_vrp`, `lotteh` and `psac_cpaior`. The original README, with build
instructions, is preserved as [ORIGINAL_README.md](ORIGINAL_README.md).
The archive is read-only. If something here is still relevant to you,
please open an issue or discussion on the new repository.

## Papers

### Scalable deep reinforcement learning in the non-stationary capacitated lot sizing problem

L van Hezewijk, NP Dellaert, WL van Jaarsveld — *International Journal of
Production Economics*, 2025

The code for this paper is available in the
[`lotteh`](https://github.com/DynaPlex/DynaPlex-legacy/tree/lotteh) branch.
Key executables:

- [`src/executables/lot_sizing/lot_sizing.cpp`](https://github.com/DynaPlex/DynaPlex-legacy/blob/lotteh/src/executables/lot_sizing/lot_sizing.cpp)
- [`src/executables/ambs_grid_search/ambs_grid_search.cpp`](https://github.com/DynaPlex/DynaPlex-legacy/blob/lotteh/src/executables/ambs_grid_search/ambs_grid_search.cpp)

## Citing

When referring to this original library, please cite:

```bibtex
@software{DynaPlex,
  author = {Akkerman, Fabian and Begnardi, Luca and {Lo Bianco}, Riccardo and Temizoz, Tarkan and Mes, Martijn and {van Jaarsveld}, Willem},
  title = {{DynaPlex}},
  url = {https://github.com/DynaPlex/DynaPlex},
  year = {2023}
}
```
