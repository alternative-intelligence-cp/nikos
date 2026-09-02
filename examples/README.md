# Examples

Small C programs exercising the checkers of NIKOS.

| File | What it demonstrates |
|---|---|
| `data_race.c` | Concurrency checker: two threads access shared data with mismatched locking. |
| `deadlock.c` | Concurrency checker: two threads acquire locks in opposite orders. |

## Running

```bash
# With the ikos driver
ikos -a concurrency examples/data_race.c

# Step by step
clang-20 -c -emit-llvm -g -O0 -Xclang -disable-O0-optnone -D__IKOS__ -pthread \
  examples/data_race.c -o data_race.bc
ikos-pp -opt=basic -entry-points=main data_race.bc -o data_race.pp.bc
ikos-analyzer -a=concurrency -d=interval -entry-points=main \
  data_race.pp.bc -o data_race.db
ikos-report data_race.db
```
