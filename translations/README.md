# Translating Red

1. Open `red_pt_BR.ts` in Qt Linguist from the Qt 6 installation.
2. Select a context and an unfinished entry. Enter the Brazilian Portuguese text in **Translation**, fill in every plural form where shown, and keep placeholders such as `%1`, `%L1` and `%n` and any HTML tags. Preserve a keyboard mnemonic on labels that use `&`.
3. Review the warnings, press **Ctrl+Enter** to accept the translation, and save the `.ts` file.
4. Build Red with `cmake --build build-i18n-pt-br --config Release --target red`. CMake compiles and embeds the `.qm`. Select **Português (Brasil)** under **Settings → General → Language**, then quit and reopen Red. Unfinished entries use their English source text.

To extract new or changed entries after a source edit, run `cmake --build build-i18n-pt-br --config Release --target update_translations`. The build directory is the one used when configuring CMake with Qt 6 LinguistTools.

The catalog covers Red's native interface and the local Qt Widgets code in KtechpitApps. The injected web overlays still have English strings for TV controls and DRM notices, SponsorBlock toasts and markers, and the dislike button's accessibility label. The app descriptions from the KtechpitApps feed, the changelog shown in **What's new**, and the exported bug-report template are also outside this catalog. See [LICENSING.md](../LICENSING.md) and [REUSE.toml](../REUSE.toml) for the proprietary source paths excluded from extraction.

## Known limitation in download history

Red saves the translated error message with each download job. After a language change, download history and bug reports can still show an earlier error in the language used when it occurred. Storing an error code and its arguments with the job would let Red translate the message in the current language when displaying it.
