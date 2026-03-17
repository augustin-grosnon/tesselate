import * as path from 'path';
import { workspace, ExtensionContext, window } from 'vscode';
import
{
    LanguageClient,
    LanguageClientOptions,
    ServerOptions,
    TransportKind
} from 'vscode-languageclient/node';

let client: LanguageClient;

export function activate(context: ExtensionContext)
{
    const includeAdvisoryDiagnostics = workspace
        .getConfiguration('srcLanguageServer')
        .get<boolean>('includeAdvisoryDiagnostics', true);

    const serverModule = context.asAbsolutePath(path.join('out', 'server.js'));

    const outputChannel = window.createOutputChannel('SRC Language Server');
    outputChannel.show();
    outputChannel.appendLine('=== SRC EXTENSION ACTIVATING ===');
    outputChannel.appendLine(`Server module: ${serverModule}`);
    outputChannel.appendLine(`Extension path: ${context.extensionPath}`);

    const serverOptions: ServerOptions =
    {
        run: { module: serverModule, transport: TransportKind.ipc },
        debug:
        {
            module: serverModule,
            transport: TransportKind.ipc,
            options: { execArgv: ['--nolazy', '--inspect=6009'] }
        }
    };

    const clientOptions: LanguageClientOptions =
    {
        documentSelector: [{ scheme: 'file', language: 'src' }],
        initializationOptions:
        {
            includeAdvisoryDiagnostics
        },
        synchronize:
        {
            configurationSection: 'srcLanguageServer',
            fileEvents: workspace.createFileSystemWatcher('**/*.src')
        },
        outputChannel
    };

    outputChannel.appendLine('Creating language client...');
    client = new LanguageClient(
        'srcLanguageServer',
        'SRC Language Server',
        serverOptions,
        clientOptions
    );

    outputChannel.appendLine('Starting language client...');
    client.start();

    outputChannel.appendLine('=== SRC EXTENSION ACTIVATED ===');
}

export function deactivate(): Thenable<void> | undefined
{
    if (!client)
    {
        return undefined;
    }
    return client.stop();
}
