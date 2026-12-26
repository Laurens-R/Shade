import { existsSync } from 'node:fs';
import * as path from 'node:path';

/// The folder with the programs of the toolset, or the text of the error.
export type toolset_result = { readonly folder: string } | { readonly error: string };

export function get_program_name(name: string): string {
    return process.platform === 'win32' ? `${name}.exe` : name;
}

/// See /docs/integrations/vscode.md#finding-the-toolset.
export function find_toolset(folder_in_settings: string, path_variable: string): toolset_result {
    const server_name = get_program_name('shade-lsp');

    if (folder_in_settings !== '') {
        //a relative path would depend on where the editor was started
        if (!path.isAbsolute(folder_in_settings)) {
            return { error: `The folder of the Shade toolset must be an absolute path: ${folder_in_settings}` };
        }

        return existsSync(path.join(folder_in_settings, server_name)) ? { folder: folder_in_settings } : { error: `There is no ${server_name} in the folder ${folder_in_settings}.` };
    }

    const folder = path_variable.split(path.delimiter).find((candidate) => path.isAbsolute(candidate) && existsSync(path.join(candidate, server_name)));

    return folder !== undefined ? { folder } : { error: `The Shade toolset cannot be found. Choose the folder with ${server_name}, or add it to PATH.` };
}
