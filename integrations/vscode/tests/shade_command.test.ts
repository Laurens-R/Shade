import assert from 'node:assert/strict';
import { existsSync, readdirSync } from 'node:fs';
import { tmpdir } from 'node:os';
import * as path from 'node:path';
import { test } from 'node:test';

import { make_dump, make_run_command } from '../source/shade_command.ts';
import { get_program_name } from '../source/toolset_finder.ts';
import { temporary_folder } from './temporary_folder.ts';

const root = path.resolve('/');
const toolset = path.join(root, 'toolset');
const project = path.join(root, 'project');
const program = path.join(toolset, get_program_name('shade'));

test('a file in the open folder has a relative path', () => {
    const file = path.join(project, 'source', 'my file.shade');

    assert.deepEqual(make_run_command(toolset, file, project, false), { program, arguments: [path.join('source', 'my file.shade')], folder: project });
    assert.deepEqual(make_run_command(toolset, file, project, true), { program, arguments: ['--debug', path.join('source', 'my file.shade')], folder: project });
});

test('the unit tests of a file', () => {
    const file = path.join(project, 'source', 'my file.shade');

    assert.deepEqual(make_run_command(toolset, file, project, false, true), { program, arguments: ['--test', path.join('source', 'my file.shade')], folder: project });
    assert.deepEqual(make_run_command(toolset, file, project, true, true), { program, arguments: ['--test', '--debug', path.join('source', 'my file.shade')], folder: project });
});

test('the unit tests of a folder', () => {
    const folder = path.join(project, 'source', 'my tests');

    assert.deepEqual(make_run_command(toolset, folder, project, false, true), { program, arguments: ['--test', path.join('source', 'my tests')], folder: project });
    assert.deepEqual(make_run_command(toolset, folder, project, true, true), { program, arguments: ['--test', '--debug', path.join('source', 'my tests')], folder: project });
});

test('the unit tests of the open folder itself', () => {
    assert.deepEqual(make_run_command(toolset, project, project, false, true), { program, arguments: ['--test', '.'], folder: project });
});

test('the unit tests of a folder outside the open folder', () => {
    assert.deepEqual(make_run_command(toolset, path.join(root, 'other'), project, false, true).arguments, ['--test', path.join(root, 'other')]);
    assert.deepEqual(make_run_command(toolset, root, project, false, true).arguments, ['--test', root]);
});

test('a file outside the open folder has its complete path', () => {
    const file = path.join(root, 'other', 'a.shade');

    assert.deepEqual(make_run_command(toolset, file, project, false), { program, arguments: [file], folder: project });
});

test('a name that starts with two dots is not outside', () => {
    assert.deepEqual(make_run_command(toolset, path.join(project, '..a.shade'), project, false).arguments, ['..a.shade']);
});

test('a name is never an option', () => {
    const file = path.join(project, '--debug.shade');

    assert.deepEqual(make_run_command(toolset, file, project, false).arguments, [file]);
});

test('without an open folder, the folder of the file is used', () => {
    assert.deepEqual(make_run_command(toolset, path.join(project, 'a.shade'), undefined, false), { program, arguments: ['a.shade'], folder: project });
});

//a script cannot take the place of a program on Windows
const needs_script = { skip: process.platform === 'win32' };

/// Makes a program that writes its arguments into the dump, except the path of the dump itself.
function add_shade(files: temporary_folder, exit_code: number, has_dump: boolean): string {
    const write = has_dump ? "require('node:fs').writeFileSync(all[path], all.filter((_, index) => index !== path).join(' '));" : '';
    files.add('toolset/shade', `#!${process.execPath}\nconst all = process.argv.slice(2);\nconst path = all.findIndex((value) => value.startsWith('--dump')) + 1;\n${write}\nconsole.error('a.shade:1:1: error: text');\nprocess.exitCode = ${exit_code};\n`, 0o755);

    return path.join(files.path, 'toolset');
}

function count_temporary_folders(): number {
    return readdirSync(tmpdir()).filter((name) => name.startsWith('shade-dump-')).length;
}

test('gives the dump and the messages', needs_script, async (context) => {
    const files = new temporary_folder(context);
    const toolset_folder = add_shade(files, 1, true);
    const file = files.add('a.shade');
    const folder_count = count_temporary_folders();

    assert.deepEqual(await make_dump(toolset_folder, file, files.path, 'ast', false), { text: '--dump-ast a.shade', messages: 'a.shade:1:1: error: text\n' });
    assert.deepEqual((await make_dump(toolset_folder, file, files.path, 'bytecode', true)).text, '--debug --dump-bytecode a.shade');
    assert.equal(count_temporary_folders(), folder_count);
});

test('no dump', needs_script, async (context) => {
    const files = new temporary_folder(context);
    const toolset_folder = add_shade(files, 1, false);

    assert.deepEqual(await make_dump(toolset_folder, files.add('a.shade'), files.path, 'bytecode', false), { text: undefined, messages: 'a.shade:1:1: error: text\n' });
});

test('a program that cannot be started', async (context) => {
    const files = new temporary_folder(context);
    const file = files.add('a.shade');

    assert.ok(!existsSync(path.join(files.path, get_program_name('shade'))));
    await assert.rejects(make_dump(files.path, file, files.path, 'ast', false), { code: 'ENOENT' });
});
