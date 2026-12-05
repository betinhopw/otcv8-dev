# Ethedor: gera src/framework/core/ethedor_chave_gerada.h com a chave que cifra o Tibia.dat/.spr do client.
# Roda no GitHub Actions ANTES de compilar. A chave vem do secret ETHEDOR_CHAVE_CLIENT (64 caracteres hex = 32 bytes)
# pela variavel de ambiente de mesmo nome. Sem a variavel, gera o arquivo SEM chave: o exe abre so arquivos normais.
# A chave nunca e escrita no log: so a "impressao digital" (sha256 da chave, 16 hex), que nao revela a chave.
# No exe ela fica embaralhada (3 tabelas + permutacao + conta por posicao), nunca inteira e seguida.
import hashlib
import os
import secrets
import sys

saida = sys.argv[1] if len(sys.argv) > 1 else os.path.join("src", "framework", "core", "ethedor_chave_gerada.h")
hexa = os.environ.get("ETHEDOR_CHAVE_CLIENT", "").strip()

cab = [
    "// GERADO por ethedor/gerar_chave_h.py - nao editar, nao commitar com chave de verdade.",
    "#pragma once",
]

if not hexa:
    cab += ["#define ETHEDOR_CHAVE_DISPONIVEL 0", 'static const char ETHEDOR_CHAVE_MARCA[] = "ETHEDOR_CRIPTO_V1:sem-chave";']
    open(saida, "w", newline="\n").write("\n".join(cab) + "\n")
    print("ethedor_chave_gerada.h: SEM chave (exe abre so arquivos normais)")
    sys.exit(0)

try:
    chave = bytes.fromhex(hexa)
except ValueError:
    print("ERRO: ETHEDOR_CHAVE_CLIENT nao e hexadecimal")
    sys.exit(1)
if len(chave) != 32:
    print("ERRO: ETHEDOR_CHAVE_CLIENT precisa ter 32 bytes (64 caracteres hex)")
    sys.exit(1)

impressao = hashlib.sha256(chave).hexdigest()[:16]
mascara = secrets.token_bytes(32)
perm = list(range(32))
secrets.SystemRandom().shuffle(perm)
# chave[i] = A[i] ^ B[perm[i]] ^ ((i * 0x3B + 0x5A) & 0xFF)
a = bytes(chave[i] ^ mascara[i] ^ ((i * 0x3B + 0x5A) & 0xFF) for i in range(32))
b = bytearray(32)
for i in range(32):
    b[perm[i]] = mascara[i]


def tabela(nome, dados):
    return "static const unsigned char %s[32] = {%s};" % (nome, ",".join("0x%02x" % x for x in dados))


cab += [
    "#define ETHEDOR_CHAVE_DISPONIVEL 1",
    tabela("ETHEDOR_CHAVE_A", a),
    tabela("ETHEDOR_CHAVE_B", b),
    tabela("ETHEDOR_CHAVE_P", perm),
    'static const char ETHEDOR_CHAVE_MARCA[] = "ETHEDOR_CRIPTO_V1:%s";' % impressao,
]
open(saida, "w", newline="\n").write("\n".join(cab) + "\n")
print("ethedor_chave_gerada.h: chave de impressao digital %s" % impressao)
