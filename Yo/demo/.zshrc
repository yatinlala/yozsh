# Run the matching build-tree modules, without installing over another Zsh
# or loading a pre-existing yo widget from the user's startup files.
module_path=( "${ZDOTDIR:A:h}/tests/Modules" $module_path )
unset ZDOTDIR
PS1='yozsh %~ %# '
