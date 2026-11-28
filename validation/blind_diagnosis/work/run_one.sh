# usage: run_one.sh <bin> <outdir> <replay> <interval>
bin=$1; o=$2; rp=$3; iv=$4
mkdir -p $o; cd $o; rm -f latency_*.csv stdout.txt
QT_QPA_PLATFORM=offscreen CLUSTER_REPLAY_FILE=$rp CLUSTER_REPLAY_INTERVAL_MS=$iv $bin > stdout.txt 2>&1 &
pid=$!
while ! grep -q "Replay finished" stdout.txt 2>/dev/null; do sleep 1; kill -0 $pid 2>/dev/null || break; done
sleep 1; kill -TERM $pid; wait $pid
