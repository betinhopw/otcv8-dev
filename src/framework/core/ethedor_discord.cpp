// Ethedor (10/12/2026): Rich Presence do Discord ("Jogando Ethedor Online"). Ver ethedor_discord.h.
// Protocolo (o mesmo das bibliotecas discord-rpc): cada mensagem = opcode (int32 little-endian) + tamanho (int32) +
// JSON. Opcode 0 = handshake {"v":1,"client_id":"..."}; o Discord responde (opcode 1) com "evt":"READY".
// Opcode 1 = comando: {"cmd":"SET_ACTIVITY","args":{"pid":N,"activity":{...}},"nonce":"..."}; resposta com o mesmo
// nonce ("evt":"ERROR" se recusou). Opcode 2 = o Discord fechou a conversa (ex.: Application ID invalido).
#include "ethedor_discord.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

namespace {

// estado compartilhado com a thread. Alocado e nunca apagado de proposito: a thread fica solta (detach) e nao pode
// achar o mutex destruido quando o jogo fecha.
struct Estado {
    std::mutex mx;
    std::condition_variable cv;
    std::string clientId;     // o que o Lua quer agora
    std::string atividade;
    uint64_t versao = 0;      // muda a cada ethedorDiscordSet
    bool threadRodando = false;
    std::string status = "desligado";
};

Estado& est()
{
    static Estado* e = new Estado();
    return *e;
}

void setStatus(const std::string& s)
{
    std::lock_guard<std::mutex> l(est().mx);
    est().status = s;
}

std::string curto(const std::string& s, size_t max)
{
    std::string r = s.substr(0, std::min(max, s.size()));
    for (char& c : r)
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    return r;
}

struct Canal {
    HANDLE h = INVALID_HANDLE_VALUE;

    bool aberto() const { return h != INVALID_HANDLE_VALUE; }

    void fechar()
    {
        if (aberto()) {
            CloseHandle(h);
            h = INVALID_HANDLE_VALUE;
        }
    }

    // o Discord abre o primeiro nome livre de discord-ipc-0 a discord-ipc-9
    bool abrir()
    {
        for (int i = 0; i < 10; i++) {
            std::string nome = "\\\\.\\pipe\\discord-ipc-" + std::to_string(i);
            h = CreateFileA(nome.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h != INVALID_HANDLE_VALUE)
                return true;
        }
        return false;
    }

    // cabecalho e corpo num buffer so (escrever separado pode chegar partido no Discord)
    bool escrever(uint32_t op, const std::string& json)
    {
        std::vector<char> buf(8 + json.size());
        uint32_t n = (uint32_t)json.size();
        memcpy(buf.data(), &op, 4);   // x86 = little-endian, igual ao que o Discord espera
        memcpy(buf.data() + 4, &n, 4);
        if (!json.empty())
            memcpy(buf.data() + 8, json.data(), json.size());
        DWORD escrito = 0;
        return WriteFile(h, buf.data(), (DWORD)buf.size(), &escrito, nullptr) && escrito == (DWORD)buf.size();
    }

    // le exatamente n bytes; espera no maximo timeoutMs (PeekNamedPipe antes: o ReadFile nunca fica preso)
    bool lerExato(char* p, DWORD n, int timeoutMs)
    {
        DWORD lido = 0;
        auto fim = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
        while (lido < n) {
            DWORD disp = 0;
            if (!PeekNamedPipe(h, nullptr, 0, nullptr, &disp, nullptr))
                return false;
            if (disp == 0) {
                if (std::chrono::steady_clock::now() > fim)
                    return false;
                Sleep(20);
                continue;
            }
            DWORD r = 0;
            DWORD quer = std::min(n - lido, disp);
            if (!ReadFile(h, p + lido, quer, &r, nullptr) || r == 0)
                return false;
            lido += r;
        }
        return true;
    }

    // uma mensagem do Discord: devolve o opcode (-1 = falhou/tempo esgotado) e o JSON
    int ler(std::string& json, int timeoutMs)
    {
        char cab[8];
        if (!lerExato(cab, 8, timeoutMs))
            return -1;
        uint32_t op = 0, n = 0;
        memcpy(&op, cab, 4);
        memcpy(&n, cab + 4, 4);
        if (n > (1u << 20))
            return -1;
        json.assign(n, '\0');
        if (n > 0 && !lerExato(&json[0], n, timeoutMs))
            return -1;
        return (int)op;
    }

    // o Discord fechou o canal? (e joga fora mensagens soltas que ele mandou sem pedirmos)
    bool vivo()
    {
        DWORD disp = 0;
        if (!PeekNamedPipe(h, nullptr, 0, nullptr, &disp, nullptr))
            return false;
        while (disp > 0) {
            std::string lixo;
            int op = ler(lixo, 500);
            if (op < 0 || op == 2)
                return false;
            if (!PeekNamedPipe(h, nullptr, 0, nullptr, &disp, nullptr))
                return false;
        }
        return true;
    }
};

void rodar()
{
    Estado& e = est();
    Canal canal;
    std::string idConectado;
    uint64_t enviada = 0;    // versao que o Discord ja recebeu
    uint64_t vista = 0;      // versao que esta thread ja leu (so acorda antes dos 5 s se aparecer uma nova)
    unsigned nonce = 0;
    auto proximaTentativa = std::chrono::steady_clock::time_point();

    for (;;) {
        std::string id, atividade;
        uint64_t versao;
        {
            std::unique_lock<std::mutex> l(e.mx);
            // acorda quando o Lua muda a atividade, ou de 5 em 5 s para ver se o Discord abriu/fechou
            e.cv.wait_for(l, std::chrono::seconds(5), [&] { return e.versao != vista; });
            id = e.clientId;
            atividade = e.atividade;
            versao = e.versao;
            vista = versao;
        }
        if (id.empty()) {
            canal.fechar();
            idConectado.clear();
            enviada = versao;
            setStatus("desligado");
            continue;
        }
        if (canal.aberto() && (idConectado != id || !canal.vivo())) {
            canal.fechar();
            enviada = 0;
            proximaTentativa = std::chrono::steady_clock::time_point(); // reconecta ja
        }
        if (!canal.aberto()) {
            auto agora = std::chrono::steady_clock::now();
            if (agora < proximaTentativa)
                continue;
            proximaTentativa = agora + std::chrono::seconds(15);
            if (!canal.abrir()) {
                setStatus("sem discord");
                continue;
            }
            setStatus("conectando");
            std::string resp;
            int op = -1;
            if (canal.escrever(0, "{\"v\":1,\"client_id\":\"" + id + "\"}"))
                op = canal.ler(resp, 5000);
            if (op != 1 || resp.find("\"READY\"") == std::string::npos) {
                setStatus("erro: o Discord recusou a conexao (" + curto(resp, 160) + ")");
                canal.fechar();
                continue;
            }
            idConectado = id;
            enviada = 0;
        }
        if (enviada == versao)
            continue;
        std::string cmd = "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + std::to_string((unsigned long)GetCurrentProcessId()) +
            ",\"activity\":" + (atividade.empty() ? std::string("null") : atividade) + "},\"nonce\":\"" +
            std::to_string(++nonce) + "\"}";
        std::string resp;
        int op = -1;
        if (canal.escrever(1, cmd))
            op = canal.ler(resp, 5000);
        if (op != 1) {
            setStatus("erro: a conexao com o Discord caiu");
            canal.fechar();
            proximaTentativa = std::chrono::steady_clock::now() + std::chrono::seconds(3);
            continue;
        }
        if (resp.find("\"evt\":\"ERROR\"") != std::string::npos)
            setStatus("erro: " + curto(resp, 240));
        else
            setStatus("ok");
        enviada = versao;
        // o Discord aceita no maximo 5 atualizacoes a cada 20 s: espaca um pouco
        std::this_thread::sleep_for(std::chrono::seconds(4));
    }
}

} // namespace

void ethedorDiscordSet(const std::string& clientId, const std::string& atividadeJson)
{
    if (clientId.size() > 25 || atividadeJson.size() > 8000)
        return;
    for (char c : clientId)
        if (c < '0' || c > '9')
            return;
    Estado& e = est();
    {
        std::lock_guard<std::mutex> l(e.mx);
        if (e.clientId == clientId && e.atividade == atividadeJson)
            return;
        e.clientId = clientId;
        e.atividade = atividadeJson;
        e.versao++;
        if (!e.threadRodando && !clientId.empty()) {
            e.threadRodando = true;
            std::thread(rodar).detach();
        }
    }
    e.cv.notify_all();
}

std::string ethedorDiscordStatus()
{
    std::lock_guard<std::mutex> l(est().mx);
    return est().status;
}

#else

void ethedorDiscordSet(const std::string&, const std::string&) {}
std::string ethedorDiscordStatus() { return "desligado"; }

#endif
