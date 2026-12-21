import * as fs from 'fs';
import * as path from 'path';
import { commands, ExtensionContext, window, workspace } from 'vscode';
import { LanguageClient, LanguageClientOptions, Location, Position, ServerOptions, TransportKind } from 'vscode-languageclient/node';

let client: LanguageClient | undefined;

function serverPath(context: ExtensionContext): string
{
    const configured = workspace.getConfiguration('tesselate').get<string>('serverPath', '');
    if (configured)
    {
        return configured;
    }
    const builds = (workspace.workspaceFolders ?? []).map(folder => folder.uri.fsPath);
    builds.push(path.resolve(context.extensionPath, '..', '..'));
    for (const root of builds)
    {
        const candidate = path.join(root, 'build', 'release', 'tesselate-lsp');
        if (fs.existsSync(candidate))
        {
            return candidate;
        }
    }
    return 'tesselate-lsp';
}

export async function activate(context: ExtensionContext): Promise<void>
{
    const command = serverPath(context);
    const serverOptions: ServerOptions = { command, transport: TransportKind.stdio };
    const clientOptions: LanguageClientOptions =
    {
        documentSelector: [{ scheme: 'file', language: 'tesselate' }],
        initializationOptions:
        {
            includeAdvisoryDiagnostics: workspace
                .getConfiguration('tesselate')
                .get<boolean>('includeAdvisoryDiagnostics', true)
        },
        synchronize:
        {
            configurationSection: 'tesselate',
            fileEvents: workspace.createFileSystemWatcher('**/*.tsl')
        }
    };
    client = new LanguageClient('tesselate', 'Tesselate', serverOptions, clientOptions);
    const started = client;
    context.subscriptions.push(commands.registerCommand(
        'tesselate.showReferences',
        (uri: string, position: Position, locations: Location[]) => commands.executeCommand(
            'editor.action.showReferences',
            started.protocol2CodeConverter.asUri(uri),
            started.protocol2CodeConverter.asPosition(position),
            locations.map(location => started.protocol2CodeConverter.asLocation(location))
        )
    ));
    try
    {
        await client.start();
    }
    catch
    {
        window.showErrorMessage(`Cannot start ${command}. Set tesselate.serverPath.`);
    }
}

export function deactivate(): Thenable<void> | undefined
{
    return client?.stop();
}
