import { Location, DefinitionParams } from 'vscode-languageserver/node';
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

        const lineText = lines[line];
        const wordRange = this.getWordRangeAtPosition(lineText, character);
        if (!wordRange)
        {
            this.logger?.log(`[DefinitionProvider] No word at L${line + 1}:${character + 1}`);
            return null;
        }

        const word = wordRange.word;
        this.logger?.log(`[DefinitionProvider] Resolve definition for '${word}' at L${line + 1}:${character + 1}`);

        const qualifiedMatch = this.getQualifiedMethodAtPosition(lineText, character);
        if (qualifiedMatch)
        {
            if (qualifiedMatch.overClass)
            {
                const classInfo = this.semanticAnalyzer.getClass(qualifiedMatch.className);
                if (classInfo)
                {
                    this.logger?.log(`[DefinitionProvider] Qualified class hit: ${qualifiedMatch.className}`);
                    return this.toLocationWithFallback(
                        params.textDocument.uri,
                        classInfo.line,
                        classInfo.column,
                        qualifiedMatch.className.length,
                        lines,
                        this.findClassDeclarationByName(lines, qualifiedMatch.className)
                    );
                }
            }

            if (qualifiedMatch.overMethod)
            {
                const declaration = this.resolveClassMethodDeclaration(qualifiedMatch.className, qualifiedMatch.methodName);
                if (declaration)
                {
                    this.logger?.log(`[DefinitionProvider] Qualified method -> class declaration: ${qualifiedMatch.className}::${qualifiedMatch.methodName}`);
                    return this.toLocation(params.textDocument.uri, declaration.line, declaration.column, qualifiedMatch.methodName.length);
                }
            }
        }

        const memberAccess = this.getMemberAccessAtPosition(lineText, character);
        if (memberAccess)
        {
            const receiverSymbol = this.semanticAnalyzer.getSymbol(memberAccess.receiver, line + 1) || this.resolveSymbolFallback(memberAccess.receiver, line + 1);
            const receiverType = receiverSymbol?.type;
            if (receiverType)
            {
                if (memberAccess.isMethodCall)
                {
                    const implementation = this.semanticAnalyzer.getFunction(`${receiverType}::${memberAccess.memberName}`);
                    if (implementation)
                    {
                        this.logger?.log(`[DefinitionProvider] Member method -> implementation: ${receiverType}::${memberAccess.memberName}`);
                        return this.toLocation(params.textDocument.uri, implementation.line, implementation.column, memberAccess.memberName.length);
                    }

                    const declaration = this.resolveClassMethodDeclaration(receiverType, memberAccess.memberName);
                    if (declaration)
                    {
                        this.logger?.log(`[DefinitionProvider] Member method -> declaration: ${receiverType}::${memberAccess.memberName}`);
                        return this.toLocation(params.textDocument.uri, declaration.line, declaration.column, memberAccess.memberName.length);
                    }
                }
                else
                {
                    const classInfo = this.semanticAnalyzer.getClass(receiverType);
                    const member = classInfo?.members.get(memberAccess.memberName);
                    if (member)
                    {
                        this.logger?.log(`[DefinitionProvider] Member property -> class field: ${receiverType}.${memberAccess.memberName}`);
                        return this.toLocation(params.textDocument.uri, member.line, member.column, memberAccess.memberName.length);
                    }
                }
            }
        }

        const methodDeclMatch = this.getMethodDeclarationAtPosition(lineText, character);
        if (methodDeclMatch)
        {
            const enclosingClass = this.findEnclosingClassName(lines, line);
            if (enclosingClass)
            {
                const implementation = this.semanticAnalyzer.getFunction(`${enclosingClass}::${methodDeclMatch}`);
                if (implementation)
                {
                    this.logger?.log(`[DefinitionProvider] Class declaration method -> implementation: ${enclosingClass}::${methodDeclMatch}`);
                    return this.toLocation(params.textDocument.uri, implementation.line, implementation.column, methodDeclMatch.length);
                }
            }
        }

        if (this.isClassTypeContext(lineText, wordRange))
        {
            const classInfo = this.semanticAnalyzer.getClass(word);
            if (classInfo)
            {
                this.logger?.log(`[DefinitionProvider] Class type context hit: ${word}`);
                return this.toLocationWithFallback(
                    params.textDocument.uri,
                    classInfo.line,
                    classInfo.column,
                    word.length,
                    lines,
                    this.findClassDeclarationByName(lines, word)
                );
            }
        }

        const symbolInfo = this.semanticAnalyzer.getSymbol(word, line + 1) || this.resolveSymbolFallback(word, line + 1);
        if (symbolInfo)
        {
            this.logger?.log(`[DefinitionProvider] Symbol hit: ${symbolInfo.name} (${symbolInfo.kind}) at L${symbolInfo.line}`);
            return this.toLocation(params.textDocument.uri, symbolInfo.line, symbolInfo.column, symbolInfo.length);
        }

        const classInfo = this.semanticAnalyzer.getClass(word);
        if (classInfo)
        {
            this.logger?.log(`[DefinitionProvider] Class fallback hit: ${word}`);
            return this.toLocationWithFallback(
                params.textDocument.uri,
                classInfo.line,
                classInfo.column,
                word.length,
                lines,
                this.findClassDeclarationByName(lines, word)
            );
        }

        const funcInfo = this.semanticAnalyzer.getFunction(word);
        if (funcInfo)
        {
            this.logger?.log(`[DefinitionProvider] Function hit: ${funcInfo.name}`);
            return this.toLocation(params.textDocument.uri, funcInfo.line, funcInfo.column, word.length);
        }

        const fallbackMethod = this.findAnyMethodByName(word);
        if (fallbackMethod)
        {
            this.logger?.log(`[DefinitionProvider] Method fallback hit: ${fallbackMethod.name}`);
            return this.toLocation(params.textDocument.uri, fallbackMethod.line, fallbackMethod.column, word.length);
        }

        this.logger?.log(`[DefinitionProvider] No definition match for '${word}' at L${line + 1}`);

        return null;
    }

    private findAnyMethodByName(methodName: string)
    {
        for (const funcInfo of this.semanticAnalyzer.getAllFunctions().values())
        {
            if (funcInfo.name === methodName || funcInfo.name.endsWith(`::${methodName}`))
            {
                return funcInfo;
            }
        }
        return null;
    }

    private getQualifiedMethodAtPosition(lineText: string, character: number): { className: string; methodName: string; overClass: boolean; overMethod: boolean } | null
    {
        const qualifiedPattern = /([a-zA-Z_][a-zA-Z0-9_]*)\s*::\s*([a-zA-Z_][a-zA-Z0-9_]*)/g;
        let match: RegExpExecArray | null;

        while ((match = qualifiedPattern.exec(lineText)) !== null)
        {
            const className = match[1];
            const methodName = match[2];

            const classStart = match.index;
            const classEnd = classStart + className.length;
            const methodStart = match.index + match[0].lastIndexOf(methodName);
            const methodEnd = methodStart + methodName.length;

            const overClass = character >= classStart && character <= classEnd;
            const overMethod = character >= methodStart && character <= methodEnd;

            if (overClass || overMethod)
            {
                return { className, methodName, overClass, overMethod };
            }
        }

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

    private getMethodDeclarationAtPosition(lineText: string, character: number): string | null
    {
        const methodPattern = /([a-zA-Z_][a-zA-Z0-9_]*)\s*\(/g;
        const excluded = new Set(['if', 'while', 'read', 'write', 'return', 'do', 'main']);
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

    private resolveClassMethodDeclaration(className: string, methodName: string)
    {
        const classInfo = this.semanticAnalyzer.getClass(className);
        if (!classInfo)
        {
            return null;
        }

        return classInfo.methods.get(methodName) || classInfo.methods.get(`${className}::${methodName}`) || null;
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

        if (/\b(inherits)\s*$/.test(before))
        {
            return true;
        }

        if (/^\s*:/.test(after) || /^\s*::/.test(after))
        {
            return true;
        }

        const declarationPattern = /([a-zA-Z_][a-zA-Z0-9_]*)\s+([a-zA-Z_][a-zA-Z0-9_]*)\s*(\[|;|,|\)|:)/g;
        let match: RegExpExecArray | null;

        while ((match = declarationPattern.exec(lineText)) !== null)
        {
            const typeName = match[1];
            const typeStart = match.index;
            const typeEnd = typeStart + typeName.length;

            if (wordRange.start >= typeStart && wordRange.end <= typeEnd)
            {
                return true;
            }
        }

        const returnTypePattern = /:\s*([a-zA-Z_][a-zA-Z0-9_]*)/g;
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
        const classStack: string[] = [];
        let pendingClass: string | null = null;

        for (let i = 0; i <= lineIndex; i++)
        {
            const line = lines[i];
            const classMatch = line.match(/\bclass\s+([a-zA-Z_][a-zA-Z0-9_]*)\b/);
            if (classMatch)
            {
                pendingClass = classMatch[1];
            }

            if (line.includes('{') && pendingClass)
            {
                classStack.push(pendingClass);
                pendingClass = null;
            }

            if (line.includes('};') && classStack.length > 0)
            {
                classStack.pop();
            }
        }

        return classStack.length > 0 ? classStack[classStack.length - 1] : null;
    }

    private resolveSymbolFallback(name: string, line: number)
    {
        const candidates = this.semanticAnalyzer.getAllSymbols().filter(symbol => symbol.name === name);
        if (candidates.length === 0)
        {
            return null;
        }

        let best = candidates[0];
        for (const candidate of candidates)
        {
            if (candidate.line <= line && candidate.line >= best.line)
            {
                best = candidate;
            }
        }

        return best;
    }

    private toLocation(uri: string, line: number, column: number, length: number): Location
    {
        return {
            uri,
            range:
            {
                start: { line: line - 1, character: column - 1 },
                end: { line: line - 1, character: column - 1 + length }
            }
        };
    }

    private toLocationWithFallback(uri: string, line: number, column: number, length: number, lines: string[], fallback: { line: number; column: number } | null): Location
    {
        if (line > 0 && column > 0)
        {
            return this.toLocation(uri, line, column, length);
        }

        if (fallback)
        {
            this.logger?.log(`[DefinitionProvider] Using source fallback location L${fallback.line}:${fallback.column}`);
            return this.toLocation(uri, fallback.line, fallback.column, length);
        }

        const safeLine = Math.max(1, Math.min(lines.length, line || 1));
        const safeColumn = Math.max(1, column || 1);
        this.logger?.log(`[DefinitionProvider] Using safe fallback location L${safeLine}:${safeColumn}`);
        return this.toLocation(uri, safeLine, safeColumn, length);
    }

    private findClassDeclarationByName(lines: string[], className: string): { line: number; column: number } | null
    {
        const classRegex = new RegExp(`\\bclass\\s+${className}\\b`);
        for (let i = 0; i < lines.length; i++)
        {
            const matchIndex = lines[i].search(classRegex);
            if (matchIndex >= 0)
            {
                return { line: i + 1, column: matchIndex + 'class '.length + 1 };
            }
        }
        return null;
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
