# FF6-MD Homebrew — SGDK Makefile (Fase 1)
# Respeta $(GDK)/mk/makefile.gen si esta disponible;
# como alternativa compatible usa $(GDK)/makefile.gen (layout estandar de SGDK).

GDK_RAW := $(if $(strip $(GDK)),$(GDK),$(GDK_WIN))
GDK_ROOT := $(patsubst %/,%,$(subst \,/,$(strip $(GDK_RAW))))
ROM_BIN ?= out/rom.bin

# Localiza el makefile generico de SGDK
GDK_MK :=
ifneq ($(GDK_ROOT),)
  ifneq ($(wildcard $(GDK_ROOT)/mk/makefile.gen),)
    GDK_MK := $(GDK_ROOT)/mk/makefile.gen
  else ifneq ($(wildcard $(GDK_ROOT)/makefile.gen),)
    GDK_MK := $(GDK_ROOT)/makefile.gen
  endif
endif

# Limite estandar de ROM para Mega Drive sin mapper (4 MiB)
MAX_ROM_BYTES := 4194304

.DEFAULT_GOAL := all
.PHONY: all release debug clean check verify-env

all: release

verify-env:
	@if [ -z "$(GDK_ROOT)" ]; then \
		echo "[ERROR] Variable GDK no definida. Configura GDK (o GDK_WIN) apuntando a tu instalacion de SGDK."; \
		exit 1; \
	fi
	@if [ -z "$(GDK_MK)" ]; then \
		echo "[ERROR] No se encontro makefile.gen en $(GDK_ROOT)/mk/makefile.gen ni en $(GDK_ROOT)/makefile.gen."; \
		exit 1; \
	fi
	@echo "[OK] SGDK GDK: $(GDK_ROOT)"
	@echo "[OK] Reglas:   $(GDK_MK)"

release: verify-env
	@$(MAKE) -f "$(GDK_MK)" GDK="$(GDK_ROOT)" release

debug: verify-env
	@$(MAKE) -f "$(GDK_MK)" GDK="$(GDK_ROOT)" debug

clean:
	@if [ -n "$(GDK_MK)" ]; then \
		$(MAKE) -f "$(GDK_MK)" GDK="$(GDK_ROOT)" clean; \
	else \
		echo "[WARN] GDK no configurado; eliminando solo el directorio out/ local."; \
		rm -rf out; \
	fi

check:
	@if [ ! -f "$(ROM_BIN)" ]; then \
		echo "[ERROR] ROM no encontrada: $(ROM_BIN)"; \
		echo "        Compila primero con 'make release' teniendo SGDK configurado."; \
		exit 1; \
	fi
	@BYTES=$$(wc -c < "$(ROM_BIN)" | tr -d '[:space:]'); \
	if [ -z "$$BYTES" ] || [ "$$BYTES" -le 0 ]; then \
		echo "[ERROR] ROM vacia: $(ROM_BIN) (0 bytes)"; \
		exit 1; \
	fi; \
	REPORT=$$(awk -v b="$$BYTES" -v max="$(MAX_ROM_BYTES)" 'BEGIN { \
		kb = b / 1024.0; \
		mb = b / 1048576.0; \
		pct = (b / max) * 100.0; \
		printf "%d bytes (%.2f KB / %.3f MB - %.1f%% de 4 MB)", b, kb, mb, pct; \
	}'); \
	echo "[OK] ROM valida: $(ROM_BIN) - $$REPORT"; \
	if [ "$$BYTES" -gt "$(MAX_ROM_BYTES)" ]; then \
		echo "[WARN] La ROM supera los 4 MB estandar de Mega Drive (requiere mapper)."; \
	fi
