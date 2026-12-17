#!/bin/bash
POS=/tmp/sf_pos3.txt
LAB=/tmp/sf_lab2.txt
LOG=/tmp/drive.log
TARGET=9847519
BUF=150000
SEED=$(( $(date +%s) % 100000 ))
REPO=/home/sandbox/chess-engine
echo "$(date '+%F %T') driver start pos=$POS" >> $LOG
while true; do
  lab=$(wc -l < $LAB 2>/dev/null || echo 0)
  pos=$(wc -l < $POS 2>/dev/null || echo 0)
  if [ "$lab" -ge "$TARGET" ]; then
    echo "$(date '+%F %T') target reached lab=$lab" >> $LOG
    break
  fi
  if [ $((pos - lab)) -lt $BUF ]; then
    SEED=$((SEED+7))
    out=$(python3 /tmp/gen_fast2.py $POS 1500 600 $SEED 2>&1 | tail -1)
    echo "$(date '+%F %T') gen seed=$SEED $out pos=$(wc -l < $POS)" >> $LOG
  else
    out=$(python3 /tmp/sf_score2.py 3000 $LAB 600 $POS 2>&1 | tail -1)
    echo "$(date '+%F %T') score $out" >> $LOG
    lab=$(wc -l < $LAB 2>/dev/null || echo 0)
    last=$(cat /tmp/last_commit_count 2>/dev/null || echo 0)
    if [ $((lab - last)) -ge 500000 ]; then
      mkdir -p $REPO/data/sf_chunks
      n=$(( $(ls $REPO/data/sf_chunks/*.gz 2>/dev/null | wc -l) + 1 ))
      sed -n "$((last+1)),${lab}p" $LAB | gzip > $REPO/data/sf_chunks/chunk_$(printf %03d $n).txt.gz
      echo $lab > /tmp/last_commit_count
      cd $REPO && git add data/sf_chunks >/dev/null 2>&1 && git commit -q -m "data: Stockfish label chunk $n (through $lab new positions)" >/dev/null 2>&1
      echo "$(date '+%F %T') committed chunk $n at lab=$lab" >> $LOG
    fi
  fi
done
echo "$(date '+%F %T') driver done lab=$(wc -l < $LAB)" >> $LOG
