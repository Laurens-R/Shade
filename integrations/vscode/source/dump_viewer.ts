import * as vscode from 'vscode';

/// Shows texts that can only be read, each in its own tab.
export class dump_viewer implements vscode.TextDocumentContentProvider, vscode.Disposable {
    private static readonly p_scheme = 'shade-dump';

    private readonly p_texts = new Map<string, string>();
    private readonly p_change = new vscode.EventEmitter<vscode.Uri>();
    private readonly p_registrations: vscode.Disposable;

    public readonly onDidChange = this.p_change.event;

    public constructor() {
        this.p_registrations = vscode.Disposable.from(
            this.p_change,
            vscode.workspace.registerTextDocumentContentProvider(dump_viewer.p_scheme, this),
            vscode.workspace.onDidCloseTextDocument((document) => {
                if (document.uri.scheme === dump_viewer.p_scheme) {
                    this.p_texts.delete(document.uri.toString());
                }
            })
        );
    }

    public provideTextDocumentContent(uri: vscode.Uri): string {
        //the editor opens the tabs of the last session again, but a dump is never stored
        return this.p_texts.get(uri.toString()) ?? 'This text is no longer available. Use the command again.';
    }

    /// Replaces the text if the same dump of the file is already open.
    public async show(file: vscode.Uri, name: string, text: string): Promise<void> {
        const uri = vscode.Uri.from({ scheme: dump_viewer.p_scheme, path: `${file.path}: ${name}` });
        this.p_texts.set(uri.toString(), text);
        this.p_change.fire(uri);

        const document = await vscode.workspace.openTextDocument(uri);
        const open_tab = vscode.window.tabGroups.all.find((group) => group.tabs.some((tab) => tab.input instanceof vscode.TabInputText && tab.input.uri.toString() === uri.toString()));
        await vscode.window.showTextDocument(document, { viewColumn: open_tab?.viewColumn ?? vscode.ViewColumn.Beside, preview: false });
    }

    public dispose(): void {
        this.p_registrations.dispose();
    }
}
