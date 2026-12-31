# usage: bench.sh prog : best of 7, to a file and to /dev/null
for out in ../f /dev/null; do
  best=999999999
  for i in 1 2 3 4 5 6 7; do
    a=$(date +%s%N); $1 > $out; b=$(date +%s%N)
    t=$(( (b-a)/1000 )); [ $t -lt $best ] && best=$t
  done
  echo "$1 -> $out: $best us"
done
