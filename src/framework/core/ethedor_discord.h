/*
 * Ethedor (10/12/2026): "Jogando Ethedor Online" no perfil do Discord (Rich Presence), pedido do Betinho.
 * - Fala com o Discord aberto no PC pelo canal local dele (named pipe \\.\pipe\discord-ipc-0 a 9): handshake com o
 *   Application ID do app "Ethedor Online" (Discord Developer Portal; o NOME do app e o que aparece em "Jogando") e
 *   depois SET_ACTIVITY com o JSON que o Lua monta (modulo game_ethedor_discord).
 * - Tudo numa thread propria: o jogo nunca espera o Discord. Discord fechado = tenta de novo a cada 15 s; Discord
 *   reaberto = conecta e manda a atividade de novo. Fechar o jogo fecha o canal e o Discord tira o "Jogando" sozinho.
 * - Fica num .cpp separado (como o ethedor_live.cpp): o windows.h nao entra no resto do client. Fora do Windows
 *   (celular) nao faz nada.
 */
#ifndef ETHEDOR_DISCORD_H
#define ETHEDOR_DISCORD_H

#include <string>

// clientId: Application ID (so numeros; "" = desliga e solta o Discord). atividadeJson: o objeto "activity" do
// SET_ACTIVITY, ja em JSON (ASCII ou UTF-8); "" = limpa a atividade. Volta na hora (a thread manda depois).
void ethedorDiscordSet(const std::string& clientId, const std::string& atividadeJson);
// "desligado" | "sem discord" | "conectando" | "ok" | "erro: ..." (para o Lua mostrar no log/teste)
std::string ethedorDiscordStatus();

#endif
