import assert from 'node:assert/strict';
import * as path from 'node:path';
import { test } from 'node:test';

import { find_toolset, get_program_name } from '../source/toolset_finder.ts';
import { temporary_folder } from './temporary_folder.ts';

const server_name = get_program_name('shade-lsp');

test('uses the folder of the setting', (context) => {
    const files = new temporary_folder(context);
    files.add(`first/${server_name}`);
    files.add(`second/${server_name}`);

    assert.deepEqual(find_toolset(path.join(files.path, 'second'), path.join(files.path, 'first')), { folder: path.join(files.path, 'second') });
});

test('does not use PATH if the folder of the setting is wrong', (context) => {
    const files = new temporary_folder(context);
    files.add(`first/${server_name}`);
    const missing_folder = path.join(files.path, 'other');

    assert.deepEqual(find_toolset(missing_folder, path.join(files.path, 'first')), { error: `There is no ${server_name} in the folder ${missing_folder}.` });
    assert.deepEqual(find_toolset('first', path.join(files.path, 'first')), { error: 'The folder of the Shade toolset must be an absolute path: first' });
});

test('uses the first folder in PATH that has the server', (context) => {
    const files = new temporary_folder(context);
    files.add('empty/other');
    files.add(`first/${server_name}`);
    files.add(`second/${server_name}`);
    const folders = ['', '.', 'empty', 'first', 'second'].map((name, index) => index < 2 ? name : path.join(files.path, name));

    assert.deepEqual(find_toolset('', folders.join(path.delimiter)), { folder: path.join(files.path, 'first') });
});

test('no toolset', () => {
    assert.deepEqual(find_toolset('', ''), { error: `The Shade toolset cannot be found. Choose the folder with ${server_name}, or add it to PATH.` });
});
