import
{
    createConnection, TextDocuments, ProposedFeatures, InitializeParams,
    TextDocumentSyncKind, InitializeResult, SemanticTokensParams
} from 'vscode-languageserver/node';
import { TextDocument } from 'vscode-languageserver-textdocument';

import { Logger, findLSPDriverBinary } from './utils';
import { LSPDriverRunner } from './lspDriverRunner';
import { DiagnosticProvider } from './diagnosticProvider';
import { SemanticTokenProvider, TOKEN_TYPES, TOKEN_MODIFIERS } from './semanticTokenProvider';
import { ASTAnalyzer } from './astAnalyzer';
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

interface DocumentCache
{
    documentVersion: number;
    lspDriverOutput: LSPDriverOutput;
    astAnalyzer: ASTAnalyzer;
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
    logger.log('SRC Language Server initializing...');

    const lspDriverPath = findLSPDriverBinary();
    if (lspDriverPath)
    {
        logger.log(`Found LSPDriver at: ${lspDriverPath}`);
    }
    else
    {
        logger.error('LSPDriver binary not found! Run: make');
    }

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

connection.onInitialized(() =>
{
    logger.log('SRC Language Server initialized and ready!');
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
    const lspDriverOutput = await lspDriverRunner.runOnText(document.getText());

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

    logger.log(`[LEXER] Tokens: ${lspDriverOutput.tokens.length}, Lex errors: ${lspDriverOutput.lexingErrors?.length || 0}, Syntax errors: ${lspDriverOutput.syntaxErrors?.length || 0}`);
    logger.log(`[AST] AST ${lspDriverOutput.ast ? 'PRESENT' : 'NULL'}`);

    logger.log('[SEMANTIC] Creating SemanticAnalyzer...');
    const semanticAnalyzer = new SemanticAnalyzer(lspDriverOutput.ast || null, logger);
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
    const astAnalyzer = new ASTAnalyzer(lspDriverOutput.ast || null, logger);

    const hoverProvider = new HoverProvider(semanticAnalyzer, logger);
    const definitionProvider = new DefinitionProvider(semanticAnalyzer, logger);
    const completionProvider = new CompletionProvider(semanticAnalyzer);
    const documentSymbolProvider = new DocumentSymbolProvider(astAnalyzer, lspDriverOutput.ast || null);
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
        astAnalyzer,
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

    const document = documents.get(params.textDocument.uri);
    if (!document)
    {
        logger.error('Document not found');
        return { data: [] };
    }

    const cache = await analyzeDocument(params.textDocument.uri, document);
    if (!cache)
    {
        return { data: [] };
    }

    const tokenProvider = new SemanticTokenProvider(
        cache.lspDriverOutput.tokens,
        cache.astAnalyzer,
        cache.semanticAnalyzer
    );

    const builder = tokenProvider.buildSemanticTokens();
    const result = builder.build();

    logger.log(`Built semantic tokens with ${result.data.length} values`);
    return result;
});

connection.onHover(async (params) =>
{
    logger.log(`[HANDLER: Hover] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character}`);
    const document = documents.get(params.textDocument.uri);
    if (!document)
    {
        logger.warn('[HANDLER: Hover] Document not found');
        return null;
    }

    const cache = await analyzeDocument(params.textDocument.uri, document);
    if (!cache)
    {
        logger.warn('[HANDLER: Hover] No cache after analysis');
        return null;
    }

    const result = cache.hoverProvider.provideHover(params, document);
    logger.log(`[HANDLER: Hover] Result: ${result ? 'provided' : 'null'}`);
    return result;
});

connection.onDefinition(async (params) =>
{
    logger.log(`[HANDLER: Definition] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character}`);
    const document = documents.get(params.textDocument.uri);
    if (!document)
    {
        logger.warn('[HANDLER: Definition] Document not found');
        return null;
    }

    const cache = await analyzeDocument(params.textDocument.uri, document);
    if (!cache)
    {
        logger.warn('[HANDLER: Definition] No cache after analysis');
        return null;
    }

    const result = cache.definitionProvider.provideDefinition(params, document);
    logger.log(`[HANDLER: Definition] Result: ${result ? 'provided' : 'null'}`);
    return result;
});

connection.onCompletion(async (params) =>
{
    logger.log(`[HANDLER: Completion] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character}`);
    const document = documents.get(params.textDocument.uri);
    if (!document)
    {
        logger.warn('[HANDLER: Completion] Document not found');
        return null;
    }

    const cache = await analyzeDocument(params.textDocument.uri, document);
    if (!cache)
    {
        logger.warn('[HANDLER: Completion] No cache after analysis');
        return null;
    }

    const result = cache.completionProvider.provideCompletion(params, document);
    logger.log(`[HANDLER: Completion] Returned ${result ? result.length || 0 : 0} items`);
    return result;
});

connection.onDocumentSymbol(async (params) =>
{
    logger.log(`[HANDLER: DocumentSymbol] ${params.textDocument.uri}`);
    const document = documents.get(params.textDocument.uri);
    if (!document)
    {
        logger.warn('[HANDLER: DocumentSymbol] Document not found');
        return null;
    }

    const cache = await analyzeDocument(params.textDocument.uri, document);
    if (!cache)
    {
        logger.warn('[HANDLER: DocumentSymbol] No cache after analysis');
        return null;
    }

    const result = cache.documentSymbolProvider.provideDocumentSymbols(params);
    logger.log(`[HANDLER: DocumentSymbol] Returned ${result ? result.length || 0 : 0} symbols`);
    return result;
});

connection.onReferences(async (params) =>
{
    logger.log(`[HANDLER: References] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character}`);
    const document = documents.get(params.textDocument.uri);
    if (!document)
    {
        logger.warn('[HANDLER: References] Document not found');
        return null;
    }

    const cache = await analyzeDocument(params.textDocument.uri, document);
    if (!cache)
    {
        logger.warn('[HANDLER: References] No cache after analysis');
        return null;
    }

    const result = cache.referenceProvider.provideReferences(params, document);
    logger.log(`[HANDLER: References] Found ${result ? result.length || 0 : 0} references`);
    return result;
});

connection.onSignatureHelp(async (params) =>
{
    logger.log(`[HANDLER: SignatureHelp] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character}`);
    const document = documents.get(params.textDocument.uri);
    if (!document)
    {
        logger.warn('[HANDLER: SignatureHelp] Document not found');
        return null;
    }

    const cache = await analyzeDocument(params.textDocument.uri, document);
    if (!cache)
    {
        logger.warn('[HANDLER: SignatureHelp] No cache after analysis');
        return null;
    }

    const result = cache.signatureHelpProvider.provideSignatureHelp(params, document);
    logger.log(`[HANDLER: SignatureHelp] Result: ${result ? 'provided' : 'null'}`);
    return result;
});

connection.onRenameRequest(async (params) =>
{
    logger.log(`[HANDLER: Rename] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character} -> "${params.newName}"`);
    const document = documents.get(params.textDocument.uri);
    if (!document)
    {
        logger.warn('[HANDLER: Rename] Document not found');
        return null;
    }

    const cache = await analyzeDocument(params.textDocument.uri, document);
    if (!cache)
    {
        logger.warn('[HANDLER: Rename] No cache after analysis');
        return null;
    }

    const result = cache.renameProvider.provideRename(params, document);
    logger.log(`[HANDLER: Rename] Result: ${result ? 'provided' : 'null'}`);
    return result;
});

connection.onPrepareRename(async (params) =>
{
    logger.log(`[HANDLER: PrepareRename] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character}`);
    const document = documents.get(params.textDocument.uri);
    if (!document)
    {
        logger.warn('[HANDLER: PrepareRename] Document not found');
        return null;
    }

    const cache = await analyzeDocument(params.textDocument.uri, document);
    if (!cache)
    {
        logger.warn('[HANDLER: PrepareRename] No cache after analysis');
        return null;
    }

    const result = cache.renameProvider.prepareRename(params.position.line, params.position.character, document);
    logger.log(`[HANDLER: PrepareRename] Result: ${result ? 'provided' : 'null'}`);
    return result;
});

connection.onCodeAction(async (params) =>
{
    logger.log(`[HANDLER: CodeAction] ${params.textDocument.uri} Range: L${params.range.start.line}-L${params.range.end.line}, Diags: ${params.context.diagnostics.length}`);
    const document = documents.get(params.textDocument.uri);
    if (!document)
    {
        logger.warn('[HANDLER: CodeAction] Document not found');
        return null;
    }

    const cache = await analyzeDocument(params.textDocument.uri, document);
    if (!cache)
    {
        logger.warn('[HANDLER: CodeAction] No cache after analysis');
        return null;
    }

    const result = cache.codeActionProvider.provideCodeActions(params, document);
    logger.log(`[HANDLER: CodeAction] Returned ${result ? result.length || 0 : 0} actions`);
    return result;
});

connection.onDocumentHighlight(async (params) =>
{
    logger.log(`[HANDLER: DocumentHighlight] ${params.textDocument.uri} @ L${params.position.line}:${params.position.character}`);
    const document = documents.get(params.textDocument.uri);
    if (!document)
    {
        logger.warn('[HANDLER: DocumentHighlight] Document not found');
        return null;
    }

    const cache = await analyzeDocument(params.textDocument.uri, document);
    if (!cache)
    {
        logger.warn('[HANDLER: DocumentHighlight] No cache after analysis');
        return null;
    }

    const result = cache.documentHighlightProvider.provideDocumentHighlights(params, document);
    logger.log(`[HANDLER: DocumentHighlight] Found ${result ? result.length || 0 : 0} highlights`);
    return result;
});

documents.listen(connection);
connection.listen();
