#!/bin/bash
set -e

# Cria arquivo de teste de 1KB
echo "[+] Gerando arquivo de teste (1KB) em tests/test_file.txt"
mkdir -p tests
rm -f tests/test_file.txt received_file.dat

dd if=/dev/urandom of=tests/test_file.txt bs=1024 count=1

# Compila tudo
echo "[+] Compilando projeto"
make clean && make all

# Inicia o receiver em background
echo "[+] Iniciando receiver em background"
sudo ./bin/receiver 8080 none 0.0 12345 &
RECEIVER_PID=$!
sleep 1

# Inicia o sender
echo "[+] Iniciando sender"
sudo ./bin/sender 127.0.0.1 8080 tests/test_file.txt

# Aguarda receiver finalizar (pode ser necessário kill se ele não sair sozinho)
sleep 2
kill $RECEIVER_PID 2>/dev/null || true

# Compara arquivos
echo "[+] Comparando arquivos"
sha256sum tests/test_file.txt received_file.dat

if cmp -s tests/test_file.txt received_file.dat; then
    echo "[OK] Arquivos idênticos! Transferência bem-sucedida."
else
    echo "[ERRO] Arquivos diferentes! Verifique logs."
    exit 1
fi
