import assert from 'node:assert/strict';

import * as vscode from 'vscode';

const maximum_wait = 10_000;

/// Repeats the question until it has an answer.
async function wait_for<value>(name: string, ask: () => value | undefined | Thenable<value | undefined>): Promise<value> {
    const end = Date.now() + maximum_wait;

    while (Date.now() < end) {
        const answer = await ask();

        if (answer !== undefined) {
            return answer;
        }

        await new Promise((resolve) => setTimeout(resolve, 50));
    }

    throw new Error(`There was no ${name}.`);
}

function get_uri(name: string): vscode.Uri {
    const folder = vscode.workspace.workspaceFolders?.[0];
    assert.ok(folder);

    return vscode.Uri.joinPath(folder.uri, name);
}

async function replace_text(document: vscode.TextDocument, text: string): Promise<void> {
    const edit = new vscode.WorkspaceEdit();
    edit.replace(document.uri, new vscode.Range(0, 0, document.lineCount, 0), text);
    assert.ok(await vscode.workspace.applyEdit(edit));
}

function wait_for_tab(name: string): Promise<vscode.TextDocument> {
    return wait_for(name, () => vscode.window.visibleTextEditors.find((editor) => editor.document.uri.path.endsWith(name))?.document);
}

async function add_file(name: string, text: string): Promise<void> {
    await vscode.workspace.fs.writeFile(get_uri(name), new TextEncoder().encode(text));
}

/// Without a place, the command uses the active editor.
async function run_program(command: string, place?: unknown): Promise<number | undefined> {
    const exit_code = new Promise<number | undefined>((resolve) => {
        const registration = vscode.tasks.onDidEndTaskProcess((event) => {
            registration.dispose();
            resolve(event.exitCode);
        });
    });
    await vscode.commands.executeCommand(command, place);

    return exit_code;
}

function make_unit_test(expected_sum: number): string {
    return `import "$lib/std/testing.shade";\n\n@test\nfunc adds_numbers() {\n    test::expect_equal(1 + 1, ${expected_sum});\n}\n`;
}

const tests: Record<string, (document: vscode.TextDocument) => Promise<void>> = {
    'the language is known': async (document) => {
        assert.equal(document.languageId, 'shade');
    },
    'go to definition finds an imported file': async (document) => {
        const places = await wait_for('definition', async () => {
            const found = await vscode.commands.executeCommand<vscode.Location[]>('vscode.executeDefinitionProvider', document.uri, new vscode.Position(2, 7));

            return found.length > 0 ? found : undefined;
        });
        assert.equal(places[0]?.uri.toString(), get_uri('shapes.shade').toString());
        assert.equal(places[0]?.range.start.character, 5);
    },
    'run gives the exit code of the program': async () => {
        assert.equal(await run_program('shade.run'), 3);
    },
    'run saves the file first': async (document) => {
        await replace_text(document, 'import "shapes.shade";\n\nexit get_size(4);\n');
        assert.equal(await run_program('shade.runDebugBuild'), 4);
        assert.ok(!document.isDirty);
    },
    'run uses the open file': async (document) => {
        const other_document = await vscode.workspace.openTextDocument(get_uri('shapes.shade'));
        await vscode.window.showTextDocument(other_document);
        assert.equal(await run_program('shade.run'), 0);
        await vscode.window.showTextDocument(document);
    },
    'run a file of the file tree that is not open': async () => {
        await add_file('closed.shade', 'exit 7;\n');
        assert.equal(await run_program('shade.run', get_uri('closed.shade')), 7);
        assert.equal(await run_program('shade.runDebugBuild', get_uri('closed.shade')), 7);
    },
    'dumps open in tabs of their own': async (document) => {
        await vscode.commands.executeCommand('shade.dumpAst', document.uri);
        assert.match((await wait_for_tab('main.shade: AST')).getText(), /function get_size/);
        await vscode.commands.executeCommand('shade.dumpBytecodeDebug', document.uri);
        const debug_text = (await wait_for_tab('main.shade: Bytecode (Debug)')).getText();
        await vscode.commands.executeCommand('shade.dumpBytecodeRelease', document.uri);
        const release_text = (await wait_for_tab('main.shade: Bytecode (Release)')).getText();
        assert.ok(debug_text.length > 0 && release_text.length > 0);
        assert.notEqual(debug_text, release_text);
    },
    'the same dump replaces its text': async (document) => {
        await replace_text(document, 'func new_function() { }\n');
        await vscode.commands.executeCommand('shade.dumpAst', document.uri);
        await wait_for('new text', () => vscode.workspace.textDocuments.find((other) => other.uri.path.endsWith('main.shade: AST') && other.getText().includes('new_function')));
        const tabs = vscode.window.tabGroups.all.flatMap((group) => group.tabs).filter((tab) => tab.label.endsWith('main.shade: AST'));
        assert.equal(tabs.length, 1);
    },
    'unit tests that pass': async (document) => {
        //a dump can be the active tab
        await vscode.window.showTextDocument(document);
        await replace_text(document, make_unit_test(2));
        assert.equal(await run_program('shade.runUnitTests'), 0);
        assert.equal(await run_program('shade.runUnitTestsDebug'), 0);
    },
    'unit tests that fail': async (document) => {
        await vscode.window.showTextDocument(document);
        await replace_text(document, make_unit_test(3));
        assert.equal(await run_program('shade.runUnitTests'), 1);
        assert.equal(await run_program('shade.runUnitTestsDebug'), 1);
    },
    'unit tests of a folder': async (document) => {
        await replace_text(document, make_unit_test(2));
        await add_file('passing/inner/sum.shade', make_unit_test(2));
        assert.equal(await run_program('shade.runUnitTests', get_uri('passing')), 0);
        assert.equal(await run_program('shade.runUnitTestsDebug', get_uri('passing')), 0);
        assert.ok(!document.isDirty);
        //the open folder itself
        assert.equal(await run_program('shade.runUnitTests', get_uri('')), 0);
        await add_file('failing/inner/sum.shade', make_unit_test(3));
        assert.equal(await run_program('shade.runUnitTests', get_uri('failing')), 1);
        assert.equal(await run_program('shade.runUnitTests', get_uri('passing')), 0);
        assert.equal(await run_program('shade.runUnitTests', get_uri('')), 1);
        //the empty part of the file tree, with several open folders
        assert.equal(await run_program('shade.runUnitTests', {}), 1);
        assert.equal(await run_program('shade.runUnitTests'), 0);
    },
    'errors appear and disappear': async (document) => {
        await replace_text(document, 'unknown();\n');
        const errors = await wait_for('error', () => {
            const found = vscode.languages.getDiagnostics(document.uri);

            return found.length > 0 ? found : undefined;
        });
        assert.equal(errors[0]?.range.end.character, 7);
        await replace_text(document, '\n');
        await wait_for('empty list', () => vscode.languages.getDiagnostics(document.uri).length === 0 ? true : undefined);
    },
    'the server can be restarted': async (document) => {
        await vscode.commands.executeCommand('shade.restartServer');
        await replace_text(document, 'unknown();\n');
        await wait_for('error', () => vscode.languages.getDiagnostics(document.uri).length > 0 ? true : undefined);
    }
};

/// The editor calls this function.
export async function run(): Promise<void> {
    const document = await vscode.workspace.openTextDocument(get_uri('main.shade'));
    await vscode.window.showTextDocument(document);
    let failure_count = 0;

    for (const [name, test] of Object.entries(tests)) {
        try {
            await test(document);
            console.log(`passed: ${name}`);
        } catch (error) {
            ++failure_count;
            console.log(`FAILED: ${name}: ${String(error)}`);
        }
    }

    if (failure_count > 0) {
        throw new Error(`${failure_count} tests failed.`);
    }
}
