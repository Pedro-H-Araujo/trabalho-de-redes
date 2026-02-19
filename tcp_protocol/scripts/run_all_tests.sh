#!/bin/bash
set -e

# Caminhos
BIN_DIR="./bin"
SCRIPTS_DIR="./scripts"
TESTS_DIR="./tests"
RESULTS_CSV="$TESTS_DIR/results.csv"
RECEIVER="$BIN_DIR/receiver"
SENDER="$BIN_DIR/sender"
PORT=8080
IP=127.0.0.1

# Compilar o projeto
echo "Compilando o projeto..."
make clean && make all

# Criar arquivos de teste
echo "Criando arquivos de teste..."
mkdir -p "$TESTS_DIR"
dd if=/dev/urandom of=$TESTS_DIR/test_1kb.dat bs=1024 count=1
[ -f $TESTS_DIR/test_1mb.dat ] || dd if=/dev/urandom of=$TESTS_DIR/test_1mb.dat bs=1M count=1
[ -f $TESTS_DIR/test_10mb.dat ] || dd if=/dev/urandom of=$TESTS_DIR/test_10mb.dat bs=10M count=1
[ -f $TESTS_DIR/test_100mb.dat ] || dd if=/dev/urandom of=$TESTS_DIR/test_100mb.dat bs=100M count=1

# Cabeçalho do CSV
echo "teste,tamanho,modelo_perda,taxa_perda,janela,timeout,pacotes_enviados,retransmissoes,tempo_total,vazao_mbps,hash_ok" > "$RESULTS_CSV"

# Função para rodar um teste
test_run() {
    local teste="$1"; local arquivo="$2"; local modelo="$3"; local taxa="$4"; local janela="$5"; local timeout="$6"
    local tam=$(stat -c %s "$arquivo")
    local base=$(basename "$arquivo")
    local metrics_file="$TESTS_DIR/metrics_${teste}.txt"
    local hash_file="$TESTS_DIR/hash_${teste}.txt"
    local hash_ok="FAIL"

    # Iniciar receiver em background
    $RECEIVER $PORT $modelo $taxa 42 > "$metrics_file" 2>&1 &
    local rcv_pid=$!
    sleep 1

    # Calcular hash original
    local hash_orig=$(sha256sum "$arquivo" | awk '{print $1}')

    # Rodar sender
    timeout 600 $SENDER $IP $PORT "$arquivo" $janela > "$hash_file" 2>&1
    sleep 1

    # Matar receiver
    kill $rcv_pid 2>/dev/null || true
    wait $rcv_pid 2>/dev/null || true

    # Extrair hash recebido
    local hash_recv=$(grep -oE '[a-f0-9]{64}' "$metrics_file" | tail -1)
    if [[ "$hash_recv" == "$hash_orig" ]]; then
        hash_ok="OK"
    fi

    # Extrair métricas
    local pacotes=$(grep 'Pacotes enviados' "$metrics_file" | awk '{print $NF}')
    local retrans=$(grep 'Retransmitidos' "$metrics_file" | awk '{print $NF}')
    local tempo=$(grep 'Tempo total' "$metrics_file" | awk '{print $NF}')
    local vazao=$(grep 'Vazão' "$metrics_file" | awk '{print $NF}')

    # Salvar no CSV
    echo "$teste,$tam,$modelo,$taxa,$janela,$timeout,$pacotes,$retrans,$tempo,$vazao,$hash_ok" >> "$RESULTS_CSV"
}

# Testes
# 1: 1MB sem perda
test_run "1_1mb_noloss" "$TESTS_DIR/test_1mb.dat" none 0.0 10 1000
# 2: 10MB sem perda
test_run "2_10mb_noloss" "$TESTS_DIR/test_10mb.dat" none 0.0 10 1000
# 3: 100MB sem perda
test_run "3_100mb_noloss" "$TESTS_DIR/test_100mb.dat" none 0.0 10 1000
# 4: 10MB 5% Bernoulli
test_run "4_10mb_5p" "$TESTS_DIR/test_10mb.dat" bernoulli 0.05 10 1000
# 5: 10MB 10% Bernoulli
test_run "5_10mb_10p" "$TESTS_DIR/test_10mb.dat" bernoulli 0.10 10 1000
# 6: 10MB 20% Bernoulli
test_run "6_10mb_20p" "$TESTS_DIR/test_10mb.dat" bernoulli 0.20 10 1000
# 7: 10MB bimodal
test_run "7_10mb_bimodal" "$TESTS_DIR/test_10mb.dat" bimodal 0.10 10 1000
# 8: 10MB janela=1
test_run "8_10mb_win1" "$TESTS_DIR/test_10mb.dat" none 0.0 1 1000
# 9: 10MB janela=5
test_run "9_10mb_win5" "$TESTS_DIR/test_10mb.dat" none 0.0 5 1000
# 10: 10MB janela=20
test_run "10_10mb_win20" "$TESTS_DIR/test_10mb.dat" none 0.0 20 1000
# 11: 10MB timeout=500ms
test_run "11_10mb_t500" "$TESTS_DIR/test_10mb.dat" none 0.0 10 500
# 12: 10MB timeout=2000ms
test_run "12_10mb_t2000" "$TESTS_DIR/test_10mb.dat" none 0.0 10 2000

echo "\nRelatório salvo em $RESULTS_CSV"
