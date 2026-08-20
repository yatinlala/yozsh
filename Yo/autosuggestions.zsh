# Optional zsh-users/zsh-autosuggestions integration. Source after setting
# your ignore patterns. Do not disable Tab or overwrite ZLE widgets.
() {
  emulate -L zsh
  local name value pattern='yo|yo[[:space:]]*'
  for name in ZSH_AUTOSUGGEST_HISTORY_IGNORE ZSH_AUTOSUGGEST_COMPLETION_IGNORE; do
    value=${(P)name}
    [[ $value == "$pattern" || $value == *"|$pattern" ]] && continue
    typeset -g "$name=${value:+($value)|}$pattern"
  done
}
