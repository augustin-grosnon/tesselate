import { Location, DefinitionParams } from 'vscode-languageserver/node';
import { pathToFileURL } from 'url';
import { TextDocument } from 'vscode-languageserver-textdocument';
import { SemanticAnalyzer } from '../semantic/semanticAnalyzer';
import { Logger } from '../utils';

interface WordRange
{
    word: string;
    start: number;
    end: number;
}

export class DefinitionProvider
{
    constructor(private semanticAnalyzer: SemanticAnalyzer, private logger?: Logger) {}

    provideDefinition(params: DefinitionParams, document: TextDocument): Location | null
    {
        const line = params.position.line;
        const character = params.position.character;
        const text = document.getText();
        const lines = text.split('\n');

        if (line >= lines.length) return null;

        const imported = this.semanticAnalyzer.getImports().find((entry) =>
            entry.line === line + 1 && character >= entry.column - 1 && character <= entry.column - 1 + entry.length);
        if (imported)
        {
            this.logger?.log(`[DefinitionProvider] Import hit: ${imported.module}`);
            return imported.file ? this.toLocation(params.textDocument.uri, { line: 1, column: 1, file: imported.file }, 0) : null;
        }

        const lineText = lines[line];
        const wordRange = this.getWordRangeAtPosition(lineText, character);
        if (!wordRange)
        {
            this.logger?.log(`[DefinitionProvider] No word at L${line + 1}:${character + 1}`);
            return null;
        }

        const word = wordRange.word;
        const uri = params.textDocument.uri;
        this.logger?.log(`[DefinitionProvider] Resolve definition for '${word}' at L${line + 1}:${character + 1}`);

        const memberAccess = this.getMemberAccessAtPosition(lineText, character);
        if (memberAccess)
        {
            const receiverType = this.semanticAnalyzer.getSymbol(memberAccess.receiver, line + 1)?.type;
            if (receiverType)
            {
                const target = memberAccess.isMethodCall
                    ? this.semanticAnalyzer.getClassMethods(receiverType, memberAccess.memberName)[0]
                    : this.semanticAnalyzer.getClassMember(receiverType, memberAccess.memberName);
                if (target)
                {
                    this.logger?.log(`[DefinitionProvider] Member hit: ${receiverType}.${memberAccess.memberName}`);
                    return this.toLocation(uri, target, memberAccess.memberName.length);
                }
            }
        }

        const methodCall = this.getMethodNameAtPosition(lineText, character);
        if (methodCall)
        {
            const enclosingClass = this.findEnclosingClassName(lines, line);
            const method = enclosingClass ? this.semanticAnalyzer.getClassMethods(enclosingClass, methodCall)[0] : undefined;
            if (method)
            {
                this.logger?.log(`[DefinitionProvider] Method hit: ${enclosingClass}.${methodCall}`);
                return this.toLocation(uri, method, methodCall.length);
            }
        }

        const classInfo = this.semanticAnalyzer.getClass(word);
        if (classInfo && this.isClassTypeContext(lineText, wordRange))
        {
            this.logger?.log(`[DefinitionProvider] Class type context hit: ${word}`);
            return this.toLocation(uri, classInfo, word.length);
        }

        const symbolInfo = this.semanticAnalyzer.getSymbol(word, line + 1);
        if (symbolInfo)
        {
            this.logger?.log(`[DefinitionProvider] Symbol hit: ${symbolInfo.name} (${symbolInfo.kind}) at L${symbolInfo.line}`);
            return this.toLocation(uri, symbolInfo, symbolInfo.length);
        }

        if (classInfo)
        {
            this.logger?.log(`[DefinitionProvider] Class fallback hit: ${word}`);
            return this.toLocation(uri, classInfo, word.length);
        }

        const funcInfo = this.semanticAnalyzer.getFunction(word);
        if (funcInfo)
        {
            this.logger?.log(`[DefinitionProvider] Function hit: ${funcInfo.name}`);
            return this.toLocation(uri, funcInfo, word.length);
        }

        this.logger?.log(`[DefinitionProvider] No definition match for '${word}' at L${line + 1}`);

        return null;
    }

    private getMemberAccessAtPosition(lineText: string, character: number): { receiver: string; memberName: string; isMethodCall: boolean } | null
    {
        const dotPattern = /([a-zA-Z_][a-zA-Z0-9_]*)\s*\.\s*([a-zA-Z_][a-zA-Z0-9_]*)/g;
        let match: RegExpExecArray | null;

        while ((match = dotPattern.exec(lineText)) !== null)
        {
            const receiver = match[1];
            const memberName = match[2];
            const memberStart = match.index + match[0].lastIndexOf(memberName);
            const memberEnd = memberStart + memberName.length;

            if (character >= memberStart && character <= memberEnd)
            {
                const afterMember = lineText.substring(memberEnd);
                const isMethodCall = /^\s*\(/.test(afterMember);
                return { receiver, memberName, isMethodCall };
            }
        }

        return null;
    }

    private getMethodNameAtPosition(lineText: string, character: number): string | null
    {
        const methodPattern = /([a-zA-Z_][a-zA-Z0-9_]*)\s*\(/g;
        const excluded = new Set(['if', 'while', 'read', 'print', 'return', 'main']);
        let match: RegExpExecArray | null;

        while ((match = methodPattern.exec(lineText)) !== null)
        {
            const methodName = match[1];
            if (excluded.has(methodName))
            {
                continue;
            }

            const start = match.index;
            const end = start + methodName.length;
            if (character >= start && character <= end)
            {
                return methodName;
            }
        }

        return null;
    }

    private isClassTypeContext(lineText: string, wordRange: WordRange): boolean
    {
        const typeName = wordRange.word;
        if (!this.semanticAnalyzer.getClass(typeName))
        {
            return false;
        }

        const before = lineText.substring(0, wordRange.start);
        const after = lineText.substring(wordRange.end + 1);

        if (/\bclass\s+$/.test(before))
        {
            return true;
        }

        if (/\bclass\s+[a-zA-Z_][a-zA-Z0-9_]*\s*:\s*([a-zA-Z_][a-zA-Z0-9_]*\s*,\s*)*$/.test(before))
        {
            return true;
        }

        let match: RegExpExecArray | null;
        const returnTypePattern = /(?::|->)\s*([a-zA-Z_][a-zA-Z0-9_]*)/g;
        while ((match = returnTypePattern.exec(lineText)) !== null)
        {
            const returnType = match[1];
            const returnStart = match.index + match[0].lastIndexOf(returnType);
            const returnEnd = returnStart + returnType.length;

            if (wordRange.start >= returnStart && wordRange.end <= returnEnd)
            {
                return true;
            }
        }

        return false;
    }

    private findEnclosingClassName(lines: string[], lineIndex: number): string | null
    {
        const classes: { name: string; depth: number }[] = [];
        let pendingClass: string | null = null;
        let depth = 0;

        for (let i = 0; i <= lineIndex; i++)
        {
            const classMatch = lines[i].match(/\bclass\s+([a-zA-Z_][a-zA-Z0-9_]*)\b/);
            if (classMatch)
            {
                pendingClass = classMatch[1];
            }

            for (const char of lines[i])
            {
                if (char === '{')
                {
                    depth++;
                    if (pendingClass)
                    {
                        classes.push({ name: pendingClass, depth });
                        pendingClass = null;
                    }
                }
                else if (char === '}')
                {
                    if (classes.length > 0 && classes[classes.length - 1].depth === depth)
                    {
                        classes.pop();
                    }
                    depth--;
                }
            }
        }

        return classes.length > 0 ? classes[classes.length - 1].name : null;
    }

    private toLocation(documentUri: string, target: { line: number; column: number; file?: string }, length: number): Location
    {
        return {
            uri: target.file ? pathToFileURL(target.file).href : documentUri,
            range:
            {
                start: { line: target.line - 1, character: target.column - 1 },
                end: { line: target.line - 1, character: target.column - 1 + length }
            }
        };
    }

    private getWordRangeAtPosition(line: string, character: number): WordRange | null
    {
        if (!line.length) return null;

        let index = Math.min(Math.max(character, 0), line.length - 1);
        if (!this.isWordChar(line[index]) && index > 0 && this.isWordChar(line[index - 1]))
        {
            index -= 1;
        }

        if (!this.isWordChar(line[index])) return null;

        let start = index;
        while (start > 0 && this.isWordChar(line[start - 1]))
        {
            start--;
        }

        let end = index;
        while (end + 1 < line.length && this.isWordChar(line[end + 1]))
        {
            end++;
        }

        const word = line.substring(start, end + 1);
        if (!/^[a-zA-Z_][a-zA-Z0-9_]*$/.test(word))
        {
            return null;
        }

        return { word, start, end };
    }

    private isWordChar(char: string): boolean
    {
        return /[a-zA-Z0-9_]/.test(char);
    }
}
