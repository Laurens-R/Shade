import * as vscode from 'vscode';

import { dump_viewer } from './dump_viewer.ts';
import { server_connection } from './server_connection.ts';
import { make_dump, make_run_command, type dump_kind } from './shade_command.ts';
import { find_toolset } from './toolset_finder.ts';

const language = 'shade';
const toolset_setting = 'shade.toolsetFolder';

let server: server_connection | undefined;

/// Shows an error if there is no toolset.
function get_toolset_folder(): string | undefined {
    const folder = vscode.workspace.getConfiguration().get<string>(toolset_setting, '').trim();
    const result = find_toolset(folder, process.env['PATH'] ?? '');

    if ('folder' in result) {
        return result.folder;
    }

    void show_setting_error(result.error);

    return undefined;
}

async function show_setting_error(text: string): Promise<void> {
    const button = 'Open Settings';

    if (await vscode.window.showErrorMessage(text, button) === button) {
        await vscode.commands.executeCommand('workbench.action.openSettings', toolset_setting);
    }
}

/// Saves the file and everything that it can import, because `shade` reads from the disk. For a folder, these are the files in it. Returns undefined if the user cancels.
async function save(uri: vscode.Uri | undefined): Promise<vscode.Uri | undefined> {
    const chosen_file = uri ?? vscode.window.activeTextEditor?.document.uri;

    if (chosen_file === undefined) {
        void vscode.window.showErrorMessage('Open a Shade file first.');
        return undefined;
    }

    for (const document of vscode.workspace.textDocuments) {
        if (document.languageId === language && document.isDirty && document.uri.scheme === 'file' && !await document.save()) {
            void vscode.window.showErrorMessage(`The file ${document.fileName} cannot be saved.`);
            return undefined;
        }
    }

    //the editor asks for a name, and then returns that of the new file
    const file = chosen_file.scheme === 'untitled' ? await vscode.workspace.save(chosen_file) : chosen_file;

    if (file !== undefined && file.scheme !== 'file') {
        void vscode.window.showErrorMessage('The file must be on this computer.');
        return undefined;
    }

    return file;
}

function get_open_folder(): string | undefined {
    return vscode.workspace.workspaceFolders?.find((folder) => folder.uri.scheme === 'file')?.uri.fsPath;
}

/// The place that a menu gives to a command. Undefined means the active editor.
function get_place(argument: unknown): vscode.Uri | undefined {
    if (argument instanceof vscode.Uri) {
        return argument;
    }

    //with several open folders, the empty part of the file tree gives an object without a place, and the editor uses the last folder for it
    return typeof argument === 'object' && argument !== null ? vscode.workspace.workspaceFolders?.at(-1)?.uri : undefined;
}

/// The path in the open folder, or the name of that folder itself.
function get_short_path(uri: vscode.Uri): string {
    const open_folder = vscode.workspace.getWorkspaceFolder(uri);

    return open_folder?.uri.fsPath === uri.fsPath ? open_folder.name : vscode.workspace.asRelativePath(uri);
}

/// With a test build, the place can also be a folder.
async function run(uri: vscode.Uri | undefined, is_debug_build: boolean, is_test_build: boolean): Promise<void> {
    const toolset_folder = get_toolset_folder();
    const file = toolset_folder !== undefined ? await save(uri) : undefined;

    if (toolset_folder === undefined || file === undefined) {
        return;
    }

    const command = make_run_command(toolset_folder, file.fsPath, get_open_folder(), is_debug_build, is_test_build);
    //the editor uses the definition to see whether the same program still runs
    const definition = { type: language, file: file.fsPath, isDebugBuild: is_debug_build, isTestBuild: is_test_build };
    const name = `${get_short_path(file)}${is_test_build ? ': Unit Tests' : ''}${is_debug_build ? ' (Debug)' : ''}`;
    const execution = new vscode.ProcessExecution(command.program, [...command.arguments], { cwd: command.folder });
    const task = new vscode.Task(definition, vscode.TaskScope.Workspace, name, 'Shade', execution, []);
    task.presentationOptions = { reveal: vscode.TaskRevealKind.Always, focus: true, clear: true };

    await vscode.tasks.executeTask(task);
}

async function dump(uri: vscode.Uri | undefined, viewer: dump_viewer, log: vscode.LogOutputChannel, kind: dump_kind, is_debug_build: boolean, name: string): Promise<void> {
    const toolset_folder = get_toolset_folder();
    const file = toolset_folder !== undefined ? await save(uri) : undefined;

    if (toolset_folder === undefined || file === undefined) {
        return;
    }

    const { text, messages } = await vscode.window.withProgress({ location: vscode.ProgressLocation.Window, title: `Shade: ${name}` }, () => make_dump(toolset_folder, file.fsPath, get_open_folder(), kind, is_debug_build));

    if (messages !== '') {
        log.info(messages.trimEnd());
    }

    if (text !== undefined) {
        await viewer.show(file, name, text);
        return;
    }

    const button = 'Show Errors';

    if (await vscode.window.showErrorMessage(`There is no ${name} of this file, because it has errors.`, button) === button) {
        log.show();
    }
}

export function activate(context: vscode.ExtensionContext): void {
    const log = vscode.window.createOutputChannel('Shade', { log: true });
    const viewer = new dump_viewer();
    const connection = new server_connection(log);
    server = connection;

    const restart = async (): Promise<void> => {
        try {
            await connection.restart(get_toolset_folder());
        } catch (error) {
            //the client has already told the user
            log.error(String(error));
        }
    };

    const add_command = (name: string, action: (uri: vscode.Uri | undefined) => Promise<void>): vscode.Disposable => {
        return vscode.commands.registerCommand(name, async (argument?: unknown) => {
            try {
                await action(get_place(argument));
            } catch (error) {
                log.error(String(error));
                void vscode.window.showErrorMessage(String(error));
            }
        });
    };

    context.subscriptions.push(
        log,
        viewer,
        connection,
        add_command('shade.run', (uri) => run(uri, false, false)),
        add_command('shade.runDebugBuild', (uri) => run(uri, true, false)),
        add_command('shade.runUnitTests', (uri) => run(uri, false, true)),
        add_command('shade.runUnitTestsDebug', (uri) => run(uri, true, true)),
        add_command('shade.dumpAst', (uri) => dump(uri, viewer, log, 'ast', false, 'AST')),
        add_command('shade.dumpBytecodeDebug', (uri) => dump(uri, viewer, log, 'bytecode', true, 'Bytecode (Debug)')),
        add_command('shade.dumpBytecodeRelease', (uri) => dump(uri, viewer, log, 'bytecode', false, 'Bytecode (Release)')),
        add_command('shade.restartServer', restart),
        vscode.workspace.onDidChangeConfiguration((change) => {
            if (change.affectsConfiguration(toolset_setting)) {
                void restart();
            }
        })
    );

    //the commands must work at once, so this does not wait for the server
    void restart();
}

export async function deactivate(): Promise<void> {
    await server?.stop();
}
