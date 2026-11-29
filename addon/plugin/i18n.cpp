#include "i18n.hpp"

#include <algorithm>
#include <map>
#include <string>

namespace rc::plugin {
namespace {
using Table = std::map<std::string, std::string, std::less<>>;

const Table& en() {
  static const Table t = {
      {"rotation", "Rotation"},
      {"noRotation", "No rotation for this specialization. Import one or update from the community."},
      {"specUnknown", "Waiting for character data…"},
      {"importClipboard", "Import from clipboard"},
      {"imported", "Rotation imported."},
      {"updateCommunity", "Update from community"},
      {"updating", "Updating…"},
      {"updateResult", "Added %d, updated %d, failed %d."},
      {"invalidFiles", "Some rotation files could not be read:"},
      {"display", "Display"},
      {"showQueue", "Show the skill queue"},
      {"scale", "Scale"},
      {"opacity", "Opacity"},
      {"hideOutOfCombat", "Hide out of combat"},
      {"locked", "Lock position"},
      {"sound", "Play a sound when you go off the rotation"},
      {"keys", "Key labels"},
      {"keysHint", "Text shown under each icon. Match your in-game key bindings."},
      {"engine", "Rotation tracking"},
      {"skipWindow", "Opener steps you may skip"},
      {"maxDeviations", "Off-script casts before switching to priority"},
      {"previewLength", "Skills shown"},
      {"flashMs", "Highlight a deviation for (ms)"},
      {"alacrityRate", "Alacrity recharge bonus"},
      {"language", "Language"},
      {"debugEvents", "Show combat events (debug)"},
      {"requiresArc", "Requires ArcDPS. The addon only shows information; it never presses keys."},
      {"opener", "Opener"},
      {"priority", "Priority"},
      {"paused", "Paused"},
  };
  return t;
}

const Table& ptBR() {
  static const Table t = {
      {"rotation", "Rotação"},
      {"noRotation", "Nenhuma rotação para esta especialização. Importe uma ou atualize pela comunidade."},
      {"specUnknown", "Aguardando dados do personagem…"},
      {"importClipboard", "Importar da área de transferência"},
      {"imported", "Rotação importada."},
      {"updateCommunity", "Atualizar pela comunidade"},
      {"updating", "Atualizando…"},
      {"updateResult", "%d adicionadas, %d atualizadas, %d com erro."},
      {"invalidFiles", "Alguns arquivos de rotação não puderam ser lidos:"},
      {"display", "Exibição"},
      {"showQueue", "Mostrar a fila de skills"},
      {"scale", "Escala"},
      {"opacity", "Opacidade"},
      {"hideOutOfCombat", "Esconder fora de combate"},
      {"locked", "Travar posição"},
      {"sound", "Tocar um som quando sair da rotação"},
      {"keys", "Rótulos das teclas"},
      {"keysHint", "Texto mostrado sob cada ícone. Use as mesmas teclas do jogo."},
      {"engine", "Acompanhamento da rotação"},
      {"skipWindow", "Passos da abertura que podem ser pulados"},
      {"maxDeviations", "Usos fora do roteiro antes de mudar para prioridade"},
      {"previewLength", "Skills mostradas"},
      {"flashMs", "Destacar um desvio por (ms)"},
      {"alacrityRate", "Bônus de recarga da alacrity"},
      {"language", "Idioma"},
      {"debugEvents", "Mostrar eventos de combate (debug)"},
      {"requiresArc", "Requer ArcDPS. O addon só mostra informação; nunca aperta teclas."},
      {"opener", "Abertura"},
      {"priority", "Prioridade"},
      {"paused", "Pausado"},
  };
  return t;
}

const Table* current = &en();
}  // namespace

void setLanguage(std::string_view lang) { current = lang == "pt-BR" ? &ptBR() : &en(); }

const char* tr(std::string_view key) {
  auto it = current->find(key);
  if (it != current->end()) return it->second.c_str();
  auto fb = en().find(key);
  if (fb != en().end()) return fb->second.c_str();
  thread_local std::string unknown;
  unknown = std::string(key);
  return unknown.c_str();
}

std::vector<std::string> i18nKeys(std::string_view lang) {
  const Table& t = lang == "pt-BR" ? ptBR() : en();
  std::vector<std::string> keys;
  for (const auto& [k, v] : t) keys.push_back(k);
  return keys;
}

}  // namespace rc::plugin
