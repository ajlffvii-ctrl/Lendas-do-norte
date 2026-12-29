name: Compilar para PS2

on:
  push:
  workflow_dispatch:
    inputs:
      testes:
        description: "Gerar também as versões de teste (VU1 desligada, sem som, moradores sem textura)"
        type: boolean
        default: false

jobs:
  build:
    runs-on: ubuntu-latest
    permissions:
      contents: write
    container: ps2dev/ps2dev:latest
    steps:
      - name: Instalar ferramentas
        run: apk add --no-cache build-base git xorriso ffmpeg

      - uses: actions/checkout@v4

      - name: Compilar o jogo e montar a ISO
        env:
          TESTES: ${{ inputs.testes }}
        run: |
          # som: musicas em PCM cru (22050 Hz, 16 bits, estereo) para o streaming e o pacote de efeitos
          mkdir -p som
          for f in assets/som/musica/*.ogg; do
            n=$(basename "$f" .ogg | tr a-z A-Z)
            ffmpeg -v error -y -i "$f" -f s16le -acodec pcm_s16le -ac 2 -ar 22050 "som/$n.PCM"
          done
          cp assets/som/SONS.PAK som/
          ls -l som
          iso() {
            rm -rf iso_root && mkdir -p iso_root
            cp lendas.elf iso_root/SLUS_209.99
            cp -r som iso_root/SOM
            printf 'BOOT2 = cdrom0:\\SLUS_209.99;1\r\nVER = 1.00\r\nVMODE = NTSC\r\n' > iso_root/SYSTEM.CNF
            xorriso -as mkisofs -o "$1" -V LENDAS_DO_NORTE -sysid PLAYSTATION -l iso_root
          }
          variant() {   # nome, flags, microprograma
            make clean >/dev/null
            make VARIANT_FLAGS="$2" VSM="$3"
            iso "testes/Teste_$1.iso"
          }
          make
          mips64r5900el-ps2-elf-size lendas.elf || true
          iso LendasDoNorte.iso
          # versoes de teste: so quando marcadas em Run workflow
          if [ "$TESTES" = "true" ]; then
            mkdir -p testes
            variant F_vu_desligada "-DLDN_VUOFF" src/vu1_draw.vsm
            variant G_sem_som "-DLDN_NOSOM" src/vu1_draw.vsm
            variant H_moradores_sem_textura "-DLDN_NPCCOR" src/vu1_draw.vsm
          fi

      # o zip do jogo leva so a ISO, para o download ficar pequeno
      - uses: actions/upload-artifact@v4
        with:
          name: LendasDoNorte-PS2
          path: LendasDoNorte.iso
          compression-level: 9
          if-no-files-found: error

      - if: ${{ inputs.testes }}
        uses: actions/upload-artifact@v4
        with:
          name: LendasDoNorte-testes
          path: testes/*.iso

      # publica a ISO em Releases, para ficar facil de encontrar e baixar
      - name: Preparar notas do release
        if: github.ref == 'refs/heads/main'
        run: |
          {
            echo "ISO do **Lendas do Norte** para PlayStation 2, compilada automaticamente a partir do codigo mais recente."
            echo
            echo "## O que mudou"
            git log -1 --pretty=%B
            echo
            echo "---"
            echo "Commit: $GITHUB_SHA"
            echo "Compilacao numero $GITHUB_RUN_NUMBER"
          } > release-notes.md
          echo "TAG=build-$GITHUB_RUN_NUMBER" >> "$GITHUB_ENV"
          echo "TITULO=Lendas do Norte - compilacao $GITHUB_RUN_NUMBER ($(TZ=UTC+3 date +%Y-%m-%d))" >> "$GITHUB_ENV"

      - name: Publicar release com a ISO
        if: github.ref == 'refs/heads/main'
        uses: softprops/action-gh-release@v2
        with:
          tag_name: ${{ env.TAG }}
          name: ${{ env.TITULO }}
          body_path: release-notes.md
          files: LendasDoNorte.iso
          fail_on_unmatched_files: true
          make_latest: "true"
