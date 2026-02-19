#!/bin/bash
set -e

BIN_DIR="./bin"
SCRIPTS_DIR="./scripts"
TESTS_DIR="./tests"
RECEIVER="$BIN_DIR/receiver"
SENDER="$BIN_DIR/sender"
PORT=8080
IP="127.0.0.1"
ARQUIVO="$TESTS_DIR/test_10mb.dat"
MODELO="bernoulli"
TAXA="0.10"
SEMENTE="42"
JANELA="10"
TIMEOUT="1000"

# Garante que o arquivo de teste existe
if [ ! -f "$ARQUIVO" ]; then
    echo "Arquivo de teste $ARQUIVO não encontrado. Gerando..."
    dd if=/dev/urandom of="$ARQUIVO" bs=10M count=1
fi

# Funcao para rodar o teste
run_repro_test() {
    idx="$1"
    metrics_file="$TESTS_DIR/repro_metrics_$idx.txt"
    hash_file="$TESTS_DIR/repro_hash_$idx.txt"
    hash_ok="FAIL"

    $RECEIVER $PORT $MODELO $TAXA $SEMENTE > "$metrics_file" 2>&1 &
    rcv_pid=$!
    sleep 1

    hash_orig=$(sha256sum "$ARQUIVO" | awk '{print $1}')
    timeout 600 $SENDER $IP $PORT "$ARQUIVO" $JANELA > "$hash_file" 2>&1
    sleep 1

    kill $rcv_pid 2>/dev/null || true
    wait $rcv_pid 2>/dev/null || true

    hash_recv=$(grep -oE '[a-f0-9]{64}' "$metrics_file" | tail -1)
    if [ "$hash_recv" = "$hash_orig" ]; then
        hash_ok="OK"
    fi

    descartados=$(grep -c 'descartado pelo modelo de perda' "$metrics_file")
    retrans=$(grep 'Retransmitidos' "$metrics_file" | awk '{print $NF}')
    tempo=$(grep 'Tempo total' "$metrics_file" | awk '{print $NF}')

    echo "$idx,$descartados,$retrans,$tempo,$hash_ok"
}
# Executa 3 vezes
echo "Execucao,Descartados,Retransmissoes,Tempo,Hash_OK" > "$TESTS_DIR/reproducibility_report.csv"
for i in 1 2 3; do
    run_repro_test "$i" >> "$TESTS_DIR/reproducibility_report.csv"
done

echo ""
echo "Relatorio de Reprodutibilidade:"
cat "$TESTS_DIR/reproducibility_report.csv"

# Checagem de igualdade dos descartes
discard1=$(awk -F, 'NR==2{print $2}' "$TESTS_DIR/reproducibility_report.csv")
discard2=$(awk -F, 'NR==3{print $2}' "$TESTS_DIR/reproducibility_report.csv")
discard3=$(awk -F, 'NR==4{print $2}' "$TESTS_DIR/reproducibility_report.csv")

if [ "$discard1" = "$discard2" ] && [ "$discard2" = "$discard3" ]; then
    echo ""
    echo "OK: Numero de pacotes descartados identico nas 3 execucoes ($discard1)"
else
    echo ""
    echo "ERRO: Numero de pacotes descartados diferente entre execucoes: $discard1, $discard2, $discard3"
fi