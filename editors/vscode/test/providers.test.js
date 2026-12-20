const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { pathToFileURL } = require('node:url');
const { TextDocument } = require('vscode-languageserver-textdocument');
const { LSPDriverRunner } = require('../out/lspDriverRunner');
const { SemanticAnalyzer } = require('../out/semantic/semanticAnalyzer');
const { DefinitionProvider } = require('../out/features/definitionProvider');
const { HoverProvider } = require('../out/features/hoverProvider');
const { CompletionProvider } = require('../out/features/completionProvider');
const { ReferenceProvider } = require('../out/features/referenceProvider');
const { RenameProvider } = require('../out/features/renameProvider');
const { DocumentSymbolProvider } = require('../out/features/documentSymbolProvider');

const fixtures = path.resolve(__dirname, '../../../tests/lsp');
const quiet = { log() {}, warn() {}, error() {} };

async function open(relative)
{
    const file = path.join(fixtures, relative);
    const text = fs.readFileSync(file, 'utf8');
    const document = TextDocument.create(pathToFileURL(file).href, 'tesselate', 1, text);
    const output = await new LSPDriverRunner(quiet).runOnText(text, file, true);
    assert.ok(output, 'the server returned no output');
    return { document, output, analyzer: new SemanticAnalyzer(output) };
}

function position(document, line, word, occurrence = 0)
{
    const text = document.getText().split('\n')[line - 1];
    let character = -1;
    for (let i = 0; i <= occurrence; i++)
    {
        character = text.indexOf(word, character + 1);
    }
    assert.ok(character >= 0, `'${word}' is not on line ${line}`);
    return { textDocument: { uri: document.uri }, position: { line: line - 1, character } };
}

function place(location)
{
    return `${path.relative(fixtures, new URL(location.uri).pathname)}:${location.range.start.line + 1}`;
}

test('go to definition reaches local and imported declarations', async () =>
{
    const { document, analyzer } = await open('imports/main.tsl');
    const definitions = new DefinitionProvider(analyzer);
    const target = (line, word, occurrence) => place(definitions.provideDefinition(position(document, line, word, occurrence), document));

    assert.equal(target(26, 'Square'), 'imports/geometry/shapes.tsl:3');
    assert.equal(target(29, 'square'), 'imports/geometry/shapes.tsl:11');
    assert.equal(target(31, 'helper'), 'imports/helper.tsl:3');
    assert.equal(target(31, 'twice'), 'imports/main.tsl:21');
    assert.equal(target(30, 'id'), 'imports/geometry/base.tsl:2');
    assert.equal(target(32, 'area'), 'imports/geometry/shapes.tsl:6');
    assert.equal(target(32, 's'), 'imports/main.tsl:26');
    assert.equal(target(18, 'geometry'), 'imports/geometry/shapes.tsl:1');
    assert.equal(target(18, 'shapes'), 'imports/geometry/shapes.tsl:1');
    assert.equal(target(19, 'helper'), 'imports/helper.tsl:1');
});

test('hover describes imported functions and inherited fields', async () =>
{
    const { document, analyzer } = await open('imports/main.tsl');
    const hovers = new HoverProvider(analyzer);
    const hover = (line, word) => hovers.provideHover(position(document, line, word), document).contents.value;

    assert.match(hover(31, 'helper'), /helper\(x: int\): int/);
    assert.match(hover(30, 'id'), /\(property\) id: int/);
    assert.match(hover(31, 'twice'), /References: 2/);
});

test('completion offers imported names', async () =>
{
    const { document, analyzer } = await open('imports/main.tsl');
    const items = new CompletionProvider(analyzer).provideCompletion(position(document, 33, 'n'), document);
    const labels = new Set(items.map((item) => item.label));

    for (const name of ['Shape', 'Square', 'square', 'describe', 'helper', 'twice', 's', 'n'])
    {
        assert.ok(labels.has(name), `no completion for '${name}'`);
    }
});

test('references and rename stay in the open file', async () =>
{
    const { document, analyzer, output } = await open('imports/main.tsl');
    const request = { ...position(document, 30, 's'), context: { includeDeclaration: true } };
    const references = new ReferenceProvider(analyzer, output.tokens).provideReferences(request, document);
    assert.deepEqual(references.map(place), ['imports/main.tsl:26', 'imports/main.tsl:29', 'imports/main.tsl:30', 'imports/main.tsl:32']);

    const rename = new RenameProvider(analyzer);
    const edits = rename.provideRename({ ...position(document, 30, 's'), newName: 'shape' }, document);
    assert.equal(edits.changes[document.uri].length, 4);

    const helperCall = position(document, 31, 'helper').position;
    assert.equal(rename.prepareRename(helperCall.line, helperCall.character, document), null);
});

test('document symbols list only the open file', async () =>
{
    const { analyzer } = await open('imports/main.tsl');
    const names = new DocumentSymbolProvider(analyzer).provideDocumentSymbols({}).map((symbol) => symbol.name);
    assert.deepEqual(names.sort(), ['main(): void', 'twice(x: int): int']);
});

test('import errors reach the editor', async () =>
{
    const { document, analyzer } = await open('import_errors/main.tsl');
    assert.equal(new DefinitionProvider(analyzer).provideDefinition(position(document, 8, 'round'), document), null);
    const messages = analyzer.getErrors().map((error) => `${error.line}:${error.column}: ${error.message}`);
    assert.deepEqual(messages, [
        "8:8: Cannot find module 'shapes.round' at 'shapes/round.tsl'",
        "9:8: Imported module 'deep/broken.tsl' has errors",
    ]);
});
