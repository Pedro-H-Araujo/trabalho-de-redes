# Protocolo de Transporte Confiável sobre UDP (Socket RAW)

## 1. Descrição Geral
Este projeto implementa um protocolo de transporte confiável inspirado no TCP, mas operando sobre UDP com Socket RAW em Linux. O objetivo é garantir a entrega correta de arquivos entre um emissor (sender) e um receptor (receiver), reproduzindo manualmente mecanismos essenciais do TCP: confiabilidade, controle de fluxo e detecção de erros.

## 2. Estrutura do Cabeçalho do Protocolo
O cabeçalho do protocolo (`protocol_header_t`) possui os seguintes campos:
- `seq_num` (uint32_t): número de sequência do pacote.
- `ack_num` (uint32_t): maior número de sequência recebido em ordem (ACK cumulativo).
- `window_size` (uint16_t): tamanho da janela do emissor.
- `flags` (uint8_t): tipo de pacote (dados, ACK, FIN, etc).
- `checksum` (uint16_t): verificação de erro (Internet checksum 16 bits).
- `reserved` (7 bytes): reservado para alinhamento/futuras extensões.

## 3. Estratégia de Controle de Janela
O sender utiliza uma janela deslizante (sliding window), permitindo o envio de múltiplos pacotes sem aguardar ACK individual. O tamanho da janela é configurável. O receiver envia ACKs cumulativos, informando o maior pacote recebido em ordem.

## 4. Política de Retransmissão e Temporização
O sender mantém um temporizador para cada pacote da janela. Se um ACK não for recebido dentro do tempo limite (timeout), o pacote é retransmitido. O valor do timeout é configurável. Retransmissões são contabilizadas para análise de desempenho.

## 5. Limitações da Implementação
- Não há controle de congestionamento (como no TCP real).
- Não há handshake completo de conexão (SYN/FIN).
- O buffer do receiver para fora de ordem é limitado.
- Não há autenticação ou criptografia.
- O desempenho pode ser limitado por overhead de logs e ambiente de testes.

## 6. Resultados da Execução
Os testes automáticos (scripts/run_all_tests.sh) geram o arquivo `tests/results.csv` com métricas de cada cenário:
- Integridade dos arquivos transferidos (hash_ok = OK).
- Métricas de tempo, vazão, pacotes enviados e retransmissões.
- O protocolo se comporta conforme esperado: mais perda resulta em mais retransmissões e menor vazão.

## 7. Comparação Conceitual com o TCP Real
- **Semelhanças:** Numeração de sequência, ACKs cumulativos, janela deslizante, retransmissão por timeout, verificação de erro.
- **Diferenças:** Não há controle de congestionamento, handshake, nem todos os estados do TCP. O protocolo é mais simples e didático, focado em confiabilidade básica.
- **Conclusão:** O protocolo implementa os principais mecanismos de confiabilidade do TCP, mas de forma simplificada e totalmente no espaço de usuário.

## Comandos de Teste (para correção e relatório)

### Teste de Transferência de Arquivo em Grande Escala
1. Gere um arquivo grande (exemplo: 1GB):
   ```bash
   dd if=/dev/urandom of=tests/test_1gb.dat bs=1M count=1024
   ```
2. Rode o receiver:
   ```bash
   sudo ./bin/receiver 8080 none 0.0 42
   ```
3. Em outro terminal, rode o sender:
   ```bash
   sudo ./bin/sender 127.0.0.1 8080 tests/test_1gb.dat 10
   ```
4. Compare o hash do arquivo original e do recebido (ou veja o campo hash_ok nos resultados).

### Teste com Perda Bernoulli
1. Receiver:
   ```bash
   sudo ./bin/receiver 8080 bernoulli 0.1 42
   ```
2. Sender:
   ```bash
   sudo ./bin/sender 127.0.0.1 8080 tests/test_10mb.dat 10
   ```

### Teste com Perda Bimodal
1. Receiver:
   ```bash
   sudo ./bin/receiver 8080 bimodal 0.1 42
   ```
2. Sender:
   ```bash
   sudo ./bin/sender 127.0.0.1 8080 tests/test_10mb.dat 10
   ```

### Teste de Janela Pequena (Stop-and-Wait)
```bash
sudo ./bin/sender 127.0.0.1 8080 tests/test_10mb.dat 1
```

### Teste de Janela Grande
```bash
sudo ./bin/sender 127.0.0.1 8080 tests/test_10mb.dat 20
```

### Teste de Timeout Curto (ajuste no código ou script, se necessário)
```bash
sudo ./bin/sender 127.0.0.1 8080 tests/test_10mb.dat 10
```

### Testes Automáticos (todos os cenários)
```bash
sudo bash scripts/run_all_tests.sh
```

### Teste de Reprodutibilidade
```bash
sudo bash scripts/test_reproducibility.sh
```

> Use estes comandos para validar cada critério do tópico 7 da avaliação e para facilitar a correção e documentação do trabalho.

## Como Executar
1. Compile o projeto:
   ```bash
   make clean && make all
   ```
2. Execute os testes automáticos:
   ```bash
   sudo bash scripts/run_all_tests.sh
   ```
3. Para testar reprodutibilidade:
   ```bash
   sudo bash scripts/test_reproducibility.sh
   ```
4. Para testes manuais, rode receiver e sender em dois terminais:
   ```bash
   sudo ./bin/receiver 8080 bernoulli 0.1 42
   sudo ./bin/sender 127.0.0.1 8080 tests/test_10mb.dat 10
   ```

## Autoria
Trabalho prático de Redes de Computadores — 2026
