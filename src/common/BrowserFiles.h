#pragma once
#ifdef __EMSCRIPTEN__
#include <emscripten.h>

// MEMFS is private to this page. No upload, localhost listener or MCP bridge.
inline void SelectBrowserFile()
{
    EM_ASM({
        const input = document.createElement('input');
        input.type = 'file';
        input.accept = '.json,application/json';
        input.onchange = async () => {
            const file = input.files[0];
            if (!file) return;
            if (file.size > 1024 * 1024) {
                alert('JSON exceeds 1 MiB');
                return;
            }
            FS.writeFile('/input.json', new Uint8Array(await file.arrayBuffer()));
            Module.selectedJSON = 1;
        };
        input.click();
    });
}

inline void DownloadBrowserFile(const char *path)
{
    EM_ASM({
        const file = UTF8ToString($0);
        const link = document.createElement('a');
        link.href = URL.createObjectURL(new Blob([FS.readFile(file)]));
        link.download = file;
        link.click();
        setTimeout(() => URL.revokeObjectURL(link.href), 30000);
    }, path);
}
#endif
