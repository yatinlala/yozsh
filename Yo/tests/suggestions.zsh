# No plugin install needed: exercise the two pattern contracts it exposes.
emulate -R zsh
setopt errexit extendedglob
ZSH_AUTOSUGGEST_HISTORY_IGNORE='newsboat|pipe-viewer'
ZSH_AUTOSUGGEST_COMPLETION_IGNORE='private *'
source ${0:A:h:h}/autosuggestions.zsh
source ${0:A:h:h}/autosuggestions.zsh
[[ 'newsboat' == ${~ZSH_AUTOSUGGEST_HISTORY_IGNORE} ]]
[[ 'private x' == ${~ZSH_AUTOSUGGEST_COMPLETION_IGNORE} ]]
for input in yo 'yo ' 'yo tell ' $'yo\tread'; do
  [[ $input == ${~ZSH_AUTOSUGGEST_COMPLETION_IGNORE} ]]
  pattern="(*)~($ZSH_AUTOSUGGEST_HISTORY_IGNORE)"
  [[ $input != ${~pattern} ]]
done
[[ yogurt != ${~ZSH_AUTOSUGGEST_COMPLETION_IGNORE} && yogurt == ${~pattern} ]]
