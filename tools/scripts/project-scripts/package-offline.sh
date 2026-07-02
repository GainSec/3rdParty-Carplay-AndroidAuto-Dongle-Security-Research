#!/bin/bash
#
# Package offline deployment for Windows WSL
# Run from: <repo-root>
#

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
TOOLS_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"
RELEASE_ROOT="$(cd "$TOOLS_DIR/.." && pwd)"
CPCTL_DIR="$TOOLS_DIR/cpctl"
CPCP_DIR="$TOOLS_DIR/cpcp"
OUT_DIR="${OUT_DIR:-$RELEASE_ROOT/packages/autopro-offline}"
CPCTL_WSL_BIN="${CPCTL_WSL_BIN:-}"
CPCTL_ARM_BIN="${CPCTL_ARM_BIN:-}"

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

log_info()  { echo -e "${GREEN}[+]${NC} $1"; }
log_warn()  { echo -e "${YELLOW}[!]${NC} $1"; }
log_error() { echo -e "${RED}[-]${NC} $1"; }

check_source() {
    log_info "Checking source files..."

    local missing=0

    # Required files
    local files=(
        "$CPCTL_DIR/www/index.html"
        "$CPCTL_DIR/www/css/cpctl.css"
        "$CPCTL_DIR/www/css/weui.min.css"
        "$CPCTL_DIR/www/js/cpctl.js"
        "$CPCTL_DIR/scripts/cpctl.sh"
        "$CPCP_DIR/cpcp-instructions.md"
        "$CPCP_DIR/cpcp-actions-args.md"
    )

    for f in "${files[@]}"; do
        if [[ ! -f "$f" ]]; then
            log_error "Missing: $f"
            missing=$((missing + 1))
        fi
    done

    if [[ $missing -gt 0 ]]; then
        log_error "$missing required files missing"
        return 1
    fi

    log_info "All required files present"

    if [[ -n "$CPCTL_WSL_BIN" && ! -f "$CPCTL_WSL_BIN" ]]; then
        log_error "CPCTL_WSL_BIN not found: $CPCTL_WSL_BIN"
        return 1
    fi

    if [[ -n "$CPCTL_ARM_BIN" && ! -f "$CPCTL_ARM_BIN" ]]; then
        log_error "CPCTL_ARM_BIN not found: $CPCTL_ARM_BIN"
        return 1
    fi

    # Optional: shim
    if [[ -f "$TOOLS_DIR/carplay-shim/carplay_shim.so" ]]; then
        log_info "Found shim: $TOOLS_DIR/carplay-shim/carplay_shim.so"
    else
        log_warn "Shim not found - will need to copy from Kali later"
    fi

    # Optional: cpcp-dynamic
    if [[ -f "$CPCP_DIR/cpcp-dynamic" ]]; then
        log_info "Found cpcp: $CPCP_DIR/cpcp-dynamic"
    else
        log_warn "cpcp-dynamic not found - will need to copy from Kali later"
    fi

    return 0
}

create_structure() {
    log_info "Creating directory structure..."

    mkdir -p "$OUT_DIR"/{binaries/{wsl,dongle},shim,www/{css,js},www-cpcp/{css,js},scripts,docs}

    log_info "Directory structure ready"
}

copy_binaries() {
    log_info "Checking optional cpctl binaries..."

    if [[ -n "$CPCTL_WSL_BIN" ]]; then
        cp "$CPCTL_WSL_BIN" "$OUT_DIR/binaries/wsl/"
        chmod +x "$OUT_DIR/binaries/wsl/$(basename "$CPCTL_WSL_BIN")"
        local wsl_size=$(ls -lh "$OUT_DIR/binaries/wsl/$(basename "$CPCTL_WSL_BIN")" | awk '{print $5}')
        log_info "WSL binary copied: $wsl_size"
    else
        log_warn "CPCTL_WSL_BIN not set; WSL cpctl binary not packaged"
    fi

    if [[ -n "$CPCTL_ARM_BIN" ]]; then
        cp "$CPCTL_ARM_BIN" "$OUT_DIR/binaries/dongle/"
        chmod +x "$OUT_DIR/binaries/dongle/$(basename "$CPCTL_ARM_BIN")"
        local arm_size=$(ls -lh "$OUT_DIR/binaries/dongle/$(basename "$CPCTL_ARM_BIN")" | awk '{print $5}')
        log_info "ARM binary copied: $arm_size"
    else
        log_warn "CPCTL_ARM_BIN not set; dongle cpctl binary not packaged"
    fi
}

copy_shim() {
    log_info "Checking for shim..."

    if [[ -f "$TOOLS_DIR/carplay-shim/carplay_shim.so" ]]; then
        cp "$TOOLS_DIR/carplay-shim/carplay_shim.so" "$OUT_DIR/shim/"
        local shim_size=$(ls -lh "$OUT_DIR/shim/carplay_shim.so" | awk '{print $5}')
        log_info "Shim copied: $shim_size"
    else
        log_warn "Shim not available locally"
        log_warn "After building on Kali, copy to $OUT_DIR/shim/carplay_shim.so"
        log_warn "Command: scp kali:/home/nigel/autopro/Release/tools/carplay-shim/carplay_shim.so $OUT_DIR/shim/"
    fi
}

copy_cpcp() {
    log_info "Checking for cpcp..."

    if [[ -f "$CPCP_DIR/cpcp-dynamic" ]]; then
        cp "$CPCP_DIR/cpcp-dynamic" "$OUT_DIR/binaries/dongle/"
        chmod +x "$OUT_DIR/binaries/dongle/cpcp-dynamic"
        local cpcp_size=$(ls -lh "$OUT_DIR/binaries/dongle/cpcp-dynamic" | awk '{print $5}')
        log_info "cpcp copied: $cpcp_size"
    else
        log_warn "cpcp-dynamic not available locally"
        log_warn "After building on Kali, copy to $OUT_DIR/binaries/dongle/cpcp-dynamic"
        log_warn "Command: scp kali:/home/nigel/autopro/Release/tools/cpcp/cpcp-dynamic $OUT_DIR/binaries/dongle/"
    fi

    # Copy cpcp www assets (different from cpctl www)
    log_info "Copying cpcp web assets..."
    if [[ -f "$CPCP_DIR/www/index.html" ]]; then
        cp "$CPCP_DIR/www/index.html" "$OUT_DIR/www-cpcp/"
        cp "$CPCP_DIR/www/css/"*.css "$OUT_DIR/www-cpcp/css/" 2>/dev/null || true
        cp "$CPCP_DIR/www/js/"*.js "$OUT_DIR/www-cpcp/js/" 2>/dev/null || true
        log_info "cpcp web assets copied"
    else
        log_warn "cpcp www assets not found at $CPCP_DIR/www/"
    fi
}

copy_www() {
    log_info "Copying web assets..."

    cp "$CPCTL_DIR/www/index.html" "$OUT_DIR/www/"
    cp "$CPCTL_DIR/www/css/"*.css "$OUT_DIR/www/css/"
    cp "$CPCTL_DIR/www/js/"*.js "$OUT_DIR/www/js/"

    log_info "Web assets copied"
}

copy_scripts() {
    log_info "Copying scripts..."

    cp "$CPCTL_DIR/scripts/cpctl.sh" "$OUT_DIR/scripts/"
    chmod +x "$OUT_DIR/scripts/cpctl.sh"

    log_info "Scripts copied"
}

copy_docs() {
    log_info "Copying documentation..."

    cp "$CPCP_DIR/cpcp-instructions.md" "$OUT_DIR/docs/"
    cp "$CPCP_DIR/cpcp-actions-args.md" "$OUT_DIR/docs/"

    log_info "Documentation copied"
}

create_tarball() {
    log_info "Creating tarball..."

    cd "$RELEASE_ROOT"
    tar czf autopro-offline.tar.gz autopro-offline/

    local size=$(ls -lh autopro-offline.tar.gz | awk '{print $5}')
    log_info "Created: $RELEASE_ROOT/autopro-offline.tar.gz ($size)"
}

show_summary() {
    echo ""
    echo "=========================================="
    echo "  Package Complete"
    echo "=========================================="
    echo ""
    echo "Contents:"
    find "$OUT_DIR" -type f | while read f; do
        local size=$(ls -lh "$f" | awk '{print $5}')
        local rel="${f#$OUT_DIR/}"
        printf "  %-45s %s\n" "$rel" "$size"
    done
    echo ""
    echo "Tarball: $RELEASE_ROOT/autopro-offline.tar.gz"
    echo ""
    echo "Next steps:"
    echo ""
    echo "  1. Build on Kali (if not already done):"
    echo "     ssh kali"
    echo "     cd /home/nigel/autopro/Release/tools/cpcp"
    echo "     make cross-dynamic   # builds cpcp-dynamic"
    echo "     make shim            # builds carplay_shim.so"
    echo ""
    echo "  2. Re-run this packager with optional binary inputs as needed:"
    echo "     CPCTL_WSL_BIN=/path/to/cpctl-linux64-static \\"
    echo "     CPCTL_ARM_BIN=/path/to/cpctl-static-nopie \\"
    echo "     $0"
    echo ""
    echo "  3. Copy cpcp/shim from Kali if needed:"
    echo "     scp kali:/home/nigel/autopro/Release/tools/cpcp/cpcp-dynamic $OUT_DIR/binaries/dongle/"
    echo "     scp kali:/home/nigel/autopro/Release/tools/carplay-shim/carplay_shim.so $OUT_DIR/shim/"
    echo ""
    echo "  4. Re-package and transfer to Windows:"
    echo "     cd $RELEASE_ROOT"
    echo "     tar czf autopro-offline.tar.gz autopro-offline/"
    echo "     scp autopro-offline.tar.gz winbox:~/"
    echo ""
    echo "  5. In WSL on Windows:"
    echo "     cd ~"
    echo "     tar xzf autopro-offline.tar.gz"
    echo "     cd autopro-offline"
    echo "     chmod +x deploy.sh binaries/wsl/* binaries/dongle/*"
    echo "     ./deploy.sh"
    echo ""
}

main() {
    echo ""
    echo "========================================"
    echo "  AutoPro Offline Package Builder"
    echo "========================================"
    echo ""

    cd "$RELEASE_ROOT"

    if ! check_source; then
        exit 1
    fi

    create_structure
    copy_binaries
    copy_cpcp
    copy_shim
    copy_www
    copy_scripts
    copy_docs

    # Ensure deploy.sh exists and is executable
    if [[ -f "$OUT_DIR/deploy.sh" ]]; then
        chmod +x "$OUT_DIR/deploy.sh"
    else
        log_error "deploy.sh missing from $OUT_DIR"
        log_warn "Expected to be created separately"
    fi

    create_tarball
    show_summary
}

main "$@"
