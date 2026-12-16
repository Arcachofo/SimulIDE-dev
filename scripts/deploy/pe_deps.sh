# Helpers for Windows (PE) DLL dependencies with MXE objdump. Sourced.
# Needs config.sh sourced first (MXE_SHARED, MXE_HOST, MXE_QT).

PE_OBJDUMP="$MXE_SHARED/usr/bin/$MXE_HOST-objdump"
PE_SEARCH=( "$MXE_QT/bin" "$MXE_SHARED/usr/$MXE_HOST/bin" "$MXE_QT/lib" )

# DLLs provided by Windows itself (case-insensitive match on the name)
PE_SYSTEM_RE='^(kernel32|user32|gdi32|advapi32|shell32|ole32|oleaut32|comdlg32|comctl32|ws2_32|wsock32|winmm|imm32|version|uxtheme|dwmapi|setupapi|crypt32|secur32|iphlpapi|netapi32|userenv|mpr|winspool\.drv|shlwapi|rpcrt4|msvcrt|ntdll|bcrypt|dnsapi|d3d9|d3d11|dxgi|dwrite|d2d1|opengl32|glu32|mf|mfplat|mfreadwrite|mfuuid|strmiids|evr|wtsapi32|authz|shcore|cfgmgr32|powrprof|hid|normaliz|dxva2|avrt|ksuser|msdmo|mfcore|propsys|winhttp|wininet|sspicli|ncrypt|wldap32|usp10|msimg32|dbghelp|psapi|api-ms-win-.*)\.dll$'

pe_deps() { # <file> -> imported DLL names
    "$PE_OBJDUMP" -p "$1" | sed -n 's/^\s*DLL Name: //p' | tr -d '\r'
}

pe_find() { # <dll name> -> path in the MXE tree, or nothing
    local d f
    for d in "${PE_SEARCH[@]}"; do
        f="$(find "$d" -maxdepth 1 -iname "$1" -print -quit 2>/dev/null)"
        [ -n "$f" ] && { echo "$f"; return 0; }
    done
    return 0
}

pe_is_system() { echo "$1" | tr 'A-Z' 'a-z' | grep -Eq "$PE_SYSTEM_RE"; }

# pe_bundle <dest dir> <pe files...>
# Copies the transitive non-system DLL closure of the files into <dest dir>.
# Fails on a dependency that is neither system nor found in MXE.
pe_bundle() {
    local dest="$1"; shift
    local -a queue=( "$@" )
    local -A seen=()
    local f dll lc src missing=0
    while [ "${#queue[@]}" -gt 0 ]; do
        f="${queue[0]}"; queue=( "${queue[@]:1}" )
        while read -r dll; do
            [ -z "$dll" ] && continue
            lc="$(echo "$dll" | tr 'A-Z' 'a-z')"
            [ -n "${seen[$lc]:-}" ] && continue
            seen[$lc]=1
            pe_is_system "$dll" && continue
            [ "$lc" = "simulide.exe" ] && continue
            if [ -e "$dest/$dll" ]; then queue+=( "$dest/$dll" ); continue; fi
            src="$(pe_find "$dll")"
            if [ -z "$src" ]; then
                echo "ERROR: $dll (needed by $(basename "$f")) not found in MXE" >&2
                missing=1; continue
            fi
            cp "$src" "$dest/$dll"
            queue+=( "$dest/$dll" )
        done < <(pe_deps "$f")
    done
    [ "$missing" = 0 ]
}

# pe_check <release dir> <pe files...>
# Verifies every non-system dependency of the files exists in <release dir>.
pe_check() {
    local rel="$1"; shift
    local f dll bad=0
    for f in "$@"; do
        while read -r dll; do
            [ -z "$dll" ] && continue
            pe_is_system "$dll" && continue
            [ "$(echo "$dll" | tr 'A-Z' 'a-z')" = "simulide.exe" ] && continue
            if [ -z "$(find "$rel" -maxdepth 1 -iname "$dll" -print -quit)" ]; then
                echo "ERROR: $(basename "$f") needs $dll, which the Windows release does not ship" >&2
                bad=1
            fi
        done < <(pe_deps "$f")
    done
    [ "$bad" = 0 ]
}
