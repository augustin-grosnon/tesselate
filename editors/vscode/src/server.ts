import
{
    createConnection, TextDocuments, ProposedFeatures, InitializeParams,
    TextDocumentSyncKind, InitializeResult, SemanticTokensParams
} from 'vscode-languageserver/node';
import { TextDocument } from 'vscode-languageserver-textdocument';
import { fileURLToPath } from 'url';

import { Logger, findLSPDriverBinary } from './utils';
import { LSPDriverRunner } from './lspDriverRunner';
import { DiagnosticProvider } from './diagnosticProvider';
import { SemanticTokenProvider, TOKEN_TYPES, TOKEN_MODIFIERS } from './semanticTokenProvider';
import { SemanticAnalyzer } from './semantic/semanticAnalyzer';
import { HoverProvider } from './features/hoverProvider';
import { DefinitionProvider } from './features/definitionProvider';
import { CompletionProvider } from './features/completionProvider';
import { DocumentSymbolProvider } from './features/documentSymbolProvider';
import { ReferenceProvider } from './features/referenceProvider';
import { SignatureHelpProvider } from './features/signatureHelpProvider';
import { RenameProvider } from './features/renameProvider';
import { CodeActionProvider } from './features/codeActionProvider';
import { DocumentHighlightProvider } from './features/documentHighlightProvider';
import { LSPDriverOutput } from './types';

const connection = createConnection(ProposedFeatures.all);
const documents = new TextDocuments(TextDocument);

const logger = new Logger(connection);
const lspDriverRunner = new LSPDriverRunner(logger);
const diagnosticProvider = new DiagnosticProvider();
const ANALYSIS_DEBOUNCE_MS = 100;
let includeAdvisoryDiagnostics = true;

function resolveIncludeAdvisoryDiagnostics(settings: unknown): boolean
{
    if (typeof settings === 'object' && settings !== null)
    {
        const top = settings as { includeAdvisoryDiagnostics?: unknown; tesselate?: { includeAdvisoryDiagnostics?: unknown } };
        if (typeof top.includeAdvisoryDiagnostics === 'boolean')
        {
            return top.includeAdvisoryDiagnostics;
        }
        if (typeof top.tesselate?.includeAdvisoryDiagnostics === 'boolean')
        {
            return top.tesselate.includeAdvisoryDiagnostics;
        }
    }
    return true;
}

interface DocumentCache
{
    documentVersion: number;
    lspDriverOutput: LSPDriverOutput;
    semanticAnalyzer: SemanticAnalyzer;
    hoverProvider: HoverProvider;
    definitionProvider: DefinitionProvider;
    completionProvider: CompletionProvider;
    documentSymbolProvider: DocumentSymbolProvider;
    referenceProvider: ReferenceProvider;
    signatureHelpProvider: SignatureHelpProvider;
    renameProvider: RenameProvider;
    codeActionProvider: CodeActionProvider;
    documentHighlightProvider: DocumentHighlightProvider;
}

const documentCache = new Map<string,DocumentCache>();
const latestAnalysisRequest = new Map<string, number>();
const pendingAnalysisTimers = new Map<string, ReturnType<typeof setTimeout>>();

function beginAnalysisRequest(uri: string): number
{
    const next = (latestAnalysisRequest.get(uri) || 0) + 1;
    latestAnalysisRequest.set(uri, next);
    return next;
}

function isLatestAnalysisRequest(uri: string, requestId: number): boolean
{
    return latestAnalysisRequest.get(uri) === requestId;
}

async function withDocumentCache<T>(
    handlerName: string,
    uri: string,
    fallback: T,
    fn: (cache: DocumentCache, document: TextDocument) => T
): Promise<T>
{
    const document = documents.get(uri);
    if (!document)
    {
        logger.warn(`[HANDLER: ${handlerName}] Document not found`);
        return fallback;
    }

    const cache = await analyzeDocument(uri, document);
    if (!cache)
    {
        logger.warn(`[HANDLER: ${handlerName}] No cache after analysis`);
        return fallback;
    }

    return fn(cache, document);
}

function scheduleAnalyzeDocument(uri: string, document: TextDocument, reason: string): void
{
    const existingTimer = pendingAnalysisTimers.get(uri);
    if (existingTimer)
    {
        clearTimeout(existingTimer);
        logger.log(`[ANALYZE SCHEDULE] Coalesced pending analysis for ${uri} (reason=${reason})`);
    }
    else
    {
        logger.log(`[ANALYZE SCHEDULE] Queued analysis for ${uri} (reason=${reason})`);
    }

    const timer = setTimeout(async () =>
    {
        pendingAnalysisTimers.delete(uri);
        const latestDocument = documents.get(uri) || document;
        logger.log(`[ANALYZE SCHEDULE] Running debounced analysis for ${uri} after ${ANALYSIS_DEBOUNCE_MS}ms`);
        await analyzeDocument(uri, latestDocument);
    }, ANALYSIS_DEBOUNCE_MS);

    pendingAnalysisTimers.set(uri, timer);
}

connection.onInitialize((params: InitializeParams) =>
{
    logger.log('Tesselate language server starting');

    const lspDriverPath = findLSPDriverBinary();
    if (lspDriverPath)
    {
        logger.log(`Found LSPDriver at: ${lspDriverPath}`);
    }
    else
    {
        logger.error('LSPDriver binary not found! Run: make');
    }

    includeAdvisoryDiagnostics = resolveIncludeAdvisoryDiagnostics(params.initializationOptions);
    logger.log(`[CONFIG] includeAdvisoryDiagnostics=${includeAdvisoryDiagnostics}`);

    const result: InitializeResult =
    {
        capabilities:
        {
            textDocumentSync: TextDocumentSyncKind.Incremental,
            semanticTokensProvider:
            {
                legend: { tokenTypes: TOKEN_TYPES, tokenModifiers: TOKEN_MODIFIERS },
                full: true
            },
            hoverProvider: true,
            definitionProvider: true,
            completionProvider:
            {
                resolveProvider: false,
                triggerCharacters: ['.', '(']
            },
            documentSymbolProvider: true,
            referencesProvider: true,
            signatureHelpProvider:
            {
                triggerCharacters: ['(', ',']
            },
            renameProvider:
            {
                prepareProvider: true
            },
            codeActionProvider:
            {
                codeActionKinds:
                [
                    'quickfix',
                    'refactor',
                    'refactor.extract',
                    'refactor.inline',
                    'refactor.rewrite',
                    'source'
                ]
            },
            documentHighlightProvider: true
        }
    };

    return result;
});

connection.onDidChangeConfiguration(async (change) =>
{
    const nextValue = resolveIncludeAdvisoryDiagnostics(change.settings);
    if (nextValue === includeAdvisoryDiagnostics)
    {
        return;
    }

    includeAdvisoryDiagnostics = nextValue;
    logger.log(`[CONFIG] includeAdvisoryDiagnostics=${includeAdvisoryDiagnostics}`);

    documentCache.clear();
    for (const document of documents.all())
    {
        await analyzeDocument(document.uri, document);
    }
});

connection.onInitialized(() =>
{
    logger.log('Tesselate language server ready');
});

documents.onDidOpen(async (change) =>
{
    logger.log(`Document opened: ${change.document.uri}`);
    await analyzeDocument(change.document.uri, change.document);
});

documents.onDidChangeContent(async (change) =>
{
    logger.log(`Document changed: ${change.document.uri}`);
    documentCache.delete(change.document.uri);
    scheduleAnalyzeDocument(change.document.uri, change.document, 'onDidChangeContent');
});

documents.onDidSave(async (change) =>
{
    logger.log(`Document saved: ${change.document.uri}`);
    documentCache.delete(change.document.uri);
    scheduleAnalyzeDocument(change.document.uri, change.document, 'onDidSave');
});

documents.onDidClose((change) =>
{
    logger.log(`Document closed: ${change.document.uri}`);

    const timer = pendingAnalysisTimers.get(change.document.uri);
    if (timer)
    {
        clearTimeout(timer);
        pendingAnalysisTimers.delete(change.document.uri);
    }

    documentCache.delete(change.document.uri);
    connection.sendDiagnostics({ uri: change.document.uri, diagnostics: [] });
});

async function analyzeDocument(uri: string, document: TextDocument): Promise<DocumentCache | null>
{
    const requestId = beginAnalysisRequest(uri);
    const requestedVersion = document.version;
    logger.log(`[ANALYZE] Document: ${uri} (v${requestedVersion}, req=${requestId})`);

    if (documentCache.has(uri))
    {
        const cache = documentCache.get(uri)!;
        if (cache.documentVersion === requestedVersion)
        {
            logger.log(`[CACHE HIT] Using cached analysis for ${uri} (v${requestedVersion})`);
            return cache;
        }

        logger.log(`[CACHE STALE] Cached v${cache.documentVersion}, requested v${requestedVersion}. Reanalyzing.`);
        documentCache.delete(uri);
    }

    logger.log(`[CACHE MISS] Running fresh analysis for ${uri} (v${requestedVersion})`);
    const documentPath = uri.startsWith('file:') ? fileURLToPath(uri) : undefined;
    const lspDriverOutput = await lspDriverRunner.runOnText(document.getText(), documentPath, includeAdvisoryDiagnostics);

    const currentDocument = documents.get(uri);
    const currentVersion = currentDocument?.version;
    if (!isLatestAnalysisRequest(uri, requestId) || currentVersion !== requestedVersion)
    {
        logger.log(`[ANALYZE STALE] Discarding req=${requestId}. Requested v${requestedVersion}, current v${currentVersion ?? 'unknown'}`);
        return null;
    }

    if (!lspDriverOutput)
    {
        logger.error(`[ANALYZE ERROR] No LSPDriver output received (v${requestedVersion})`);
        connection.sendDiagnostics({ uri, diagnostics: [] });
        return null;
    }

    logger.log(`[LSPDriver] Tokens: ${lspDriverOutput.tokens.length}, Lex errors: ${lspDriverOutput.lexingErrors?.length || 0}, Syntax errors: ${lspDriverOutput.syntaxErrors?.length || 0}`);
    logger.log(`[AST] AST ${lspDriverOutput.ast ? 'PRESENT' : 'NULL'}`);

    logger.log('[SEMANTIC] Creating SemanticAnalyzer...');
    const semanticAnalyzer = new SemanticAnalyzer(lspDriverOutput, logger);
    const semanticErrors = semanticAnalyzer.getErrors();
    logger.log(`[SEMANTIC] Analysis complete: ${semanticErrors.length} semantic errors`);
    for (const error of semanticErrors)
    {
        logger.log(`[SEMANTIC ERROR] ${error.message}`);
    }

    logger.log('[DIAGNOSTICS] Creating diagnostics...');
    const diagnostics = diagnosticProvider.createAllDiagnostics(
        uri,
        lspDriverOutput.lexingErrors,
        lspDriverOutput.syntaxErrors,
        semanticErrors
    );

    logger.log(`[DIAGNOSTICS] Total: ${diagnostics.length} (Lex: ${lspDriverOutput.lexingErrors?.length || 0}, Syntax: ${lspDriverOutput.syntaxErrors?.length || 0}, Semantic: ${semanticErrors.length})`);
    logger.log(`[DIAGNOSTICS] Publishing for ${uri} at version ${requestedVersion} (req=${requestId})`);
    connection.sendDiagnostics({ uri, diagnostics });

    logger.log('[PROVIDERS] Creating all feature providers...');

    const hoverProvider = new HoverProvider(semanticAnalyzer, logger);
    const definitionProvider = new DefinitionProvider(semanticAnalyzer, logger);
    const completionProvider = new CompletionProvider(semanticAnalyzer);
    const documentSymbolProvider = new DocumentSymbolProvider(semanticAnalyzer);
    const referenceProvider = new ReferenceProvider(semanticAnalyzer, lspDriverOutput.tokens);
    const signatureHelpProvider = new SignatureHelpProvider(semanticAnalyzer);
    const renameProvider = new RenameProvider(semanticAnalyzer);
    const codeActionProvider = new CodeActionProvider(semanticAnalyzer);
    const documentHighlightProvider = new DocumentHighlightProvider(semanticAnalyzer);
    logger.log('[PROVIDERS] All providers created successfully');

    const cache: DocumentCache =
    {
        documentVersion: requestedVersion,
        lspDriverOutput,
        semanticAnalyzer,
        hoverProvider,
        definitionProvider,
        completionProvider,
        documentSymbolProvider,
        referenceProvider,
        signatureHelpProvider,
        renameProvider,
        codeActionProvider,
        documentHighlightProvider
    };

    documentCache.set(uri, cache);
    logger.log(`[CACHE] Cached analysis for ${uri} (v${requestedVersion}, req=${requestId})`);
    return cache;
}

connection.languages.semanticTokens.on(async (params: SemanticTokensParams) =>
{
    logger.log(`[HANDLER: SemanticTokens] Request for: ${params.textDocument.uri}`);
    return withDocumentCache('SemanticTokens', params.textDocument.uri, { data: [] as number[] }, (cache) =>
    {
        const tokenProvider = new SemanticTokenProvider(
            cache.lspDriverOutput.tokens,
            cache.semanticAnalyzer
        );
        const result = tokenProvider.buildSemanticTokens().build();
        logger.log(`[HANDLER: SemanticTokens] Built ${result.data.length} values`);
        return result;
    });
});

connection.onHover(async (params) =>
{
    logger.log(`[HANDLER: Hover] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character}`);
    return withDocumentCache('Hover', params.textDocument.uri, null, (cache, doc) =>
    {
        const result = cache.hoverProvider.provideHover(params, doc);
        logger.log(`[HANDLER: Hover] Result: ${result ? 'provided' : 'null'}`);
        return result;
    });
});

connection.onDefinition(async (params) =>
{
    logger.log(`[HANDLER: Definition] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character}`);
    return withDocumentCache('Definition', params.textDocument.uri, null, (cache, doc) =>
    {
        const result = cache.definitionProvider.provideDefinition(params, doc);
        logger.log(`[HANDLER: Definition] Result: ${result ? 'provided' : 'null'}`);
        return result;
    });
});

connection.onCompletion(async (params) =>
{
    logger.log(`[HANDLER: Completion] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character}`);
    return withDocumentCache('Completion', params.textDocument.uri, null, (cache, doc) =>
    {
        const result = cache.completionProvider.provideCompletion(params, doc);
        logger.log(`[HANDLER: Completion] Returned ${result ? result.length || 0 : 0} items`);
        return result;
    });
});

connection.onDocumentSymbol(async (params) =>
{
    logger.log(`[HANDLER: DocumentSymbol] ${params.textDocument.uri}`);
    return withDocumentCache('DocumentSymbol', params.textDocument.uri, null, (cache) =>
    {
        const result = cache.documentSymbolProvider.provideDocumentSymbols(params);
        logger.log(`[HANDLER: DocumentSymbol] Returned ${result ? result.length || 0 : 0} symbols`);
        return result;
    });
});

connection.onReferences(async (params) =>
{
    logger.log(`[HANDLER: References] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character}`);
    return withDocumentCache('References', params.textDocument.uri, null, (cache, doc) =>
    {
        const result = cache.referenceProvider.provideReferences(params, doc);
        logger.log(`[HANDLER: References] Found ${result ? result.length || 0 : 0} references`);
        return result;
    });
});

connection.onSignatureHelp(async (params) =>
{
    logger.log(`[HANDLER: SignatureHelp] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character}`);
    return withDocumentCache('SignatureHelp', params.textDocument.uri, null, (cache, doc) =>
    {
        const result = cache.signatureHelpProvider.provideSignatureHelp(params, doc);
        logger.log(`[HANDLER: SignatureHelp] Result: ${result ? 'provided' : 'null'}`);
        return result;
    });
});

connection.onRenameRequest(async (params) =>
{
    logger.log(`[HANDLER: Rename] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character} -> "${params.newName}"`);
    return withDocumentCache('Rename', params.textDocument.uri, null, (cache, doc) =>
    {
        const result = cache.renameProvider.provideRename(params, doc);
        logger.log(`[HANDLER: Rename] Result: ${result ? 'provided' : 'null'}`);
        return result;
    });
});

connection.onPrepareRename(async (params) =>
{
    logger.log(`[HANDLER: PrepareRename] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character}`);
    return withDocumentCache('PrepareRename', params.textDocument.uri, null, (cache, doc) =>
    {
        const result = cache.renameProvider.prepareRename(params.position.line, params.position.character, doc);
        logger.log(`[HANDLER: PrepareRename] Result: ${result ? 'provided' : 'null'}`);
        return result;
    });
});

connection.onCodeAction(async (params) =>
{
    logger.log(`[HANDLER: CodeAction] ${params.textDocument.uri} Range: L${params.range.start.line}-L${params.range.end.line}, Diags: ${params.context.diagnostics.length}`);
    return withDocumentCache('CodeAction', params.textDocument.uri, null, (cache, doc) =>
    {
        const result = cache.codeActionProvider.provideCodeActions(params, doc);
        logger.log(`[HANDLER: CodeAction] Returned ${result ? result.length || 0 : 0} actions`);
        return result;
    });
});

connection.onDocumentHighlight(async (params) =>
{
    logger.log(`[HANDLER: DocumentHighlight] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character}`);
    return withDocumentCache('DocumentHighlight', params.textDocument.uri, null, (cache, doc) =>
    {
        const result = cache.documentHighlightProvider.provideDocumentHighlights(params, doc);
        logger.log(`[HANDLER: DocumentHighlight] Found ${result ? result.length || 0 : 0} highlights`);
        return result;
    });
});

documents.listen(connection);
connection.listen();
