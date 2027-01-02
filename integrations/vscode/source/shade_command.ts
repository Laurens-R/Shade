import { execFile } from 'node:child_process';
import { mkdtemp, readFile, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import * as path from 'node:path';

import { get_program_name } from './toolset_finder.ts';

/// How a program is started.
export interface shade_command {
    readonly program: string;
    readonly arguments: readonly string[];
    readonly folder: string;
}

export type dump_kind = 'ast' | 'bytecode';

export interface dump_result {
    /// Undefined if `shade` has not written it.
    readonly text: string | undefined;
    /// The errors and warnings of `shade`.
    readonly messages: string;
}

/// Without an open folder, the program runs in the folder of the file. See /docs/integrations/vscode.md#running-a-program.
export function make_command(toolset_folder: string, file: string, open_folder: string | undefined, options: readonly string[]): shade_command {
    const folder = open_folder ?? path.dirname(file);
    const relative_file = path.relative(folder, file);
    const is_outside = relative_file === '..' || relative_file.startsWith(`..${path.sep}`) || path.isAbsolute(relative_file);
    //a name that starts with `--` would be read as an option
    const is_like_option = relative_file.startsWith('--');

    return {
        program: path.join(toolset_folder, get_program_name('shade')),
        arguments: [...options, is_outside || is_like_option ? file : relative_file],
        folder
    };
}

export function make_run_command(toolset_folder: string, file: string, open_folder: string | undefined, is_debug_build: boolean, is_test_build = false): shade_command {
    return make_command(toolset_folder, file, open_folder, [...(is_test_build ? ['--test'] : []), ...(is_debug_build ? ['--debug'] : [])]);
}

/// Starts `shade` and waits for it. An exception means that it could not be started. See /docs/integrations/vscode.md#showing-the-ast-and-bytecode.
export async function make_dump(toolset_folder: string, file: string, open_folder: string | undefined, kind: dump_kind, is_debug_build: boolean): Promise<dump_result> {
    const temporary_folder = await mkdtemp(path.join(tmpdir(), 'shade-dump-'));

    try {
        const dump_file = path.join(temporary_folder, 'dump.txt');
        const command = make_command(toolset_folder, file, open_folder, [...(is_debug_build ? ['--debug'] : []), `--dump-${kind}`, dump_file]);
        const messages = await run(command);
        //with compile errors, there can still be an AST
        const text = await readFile(dump_file, 'utf8').catch(() => undefined);

        return { text, messages };
    } finally {
        await rm(temporary_folder, { recursive: true, force: true });
    }
}

/// Returns the error stream.
function run(command: shade_command): Promise<string> {
    return new Promise((resolve, reject) => {
        execFile(command.program, command.arguments, { cwd: command.folder, maxBuffer: Infinity }, (error, _output, messages) => {
            //an exit code is a number, and a text means that the program did not start
            if (typeof error?.code === 'string') {
                reject(error);
            } else {
                resolve(messages);
            }
        });
    });
}
