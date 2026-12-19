import { SignatureHelp, SignatureInformation, ParameterInformation, SignatureHelpParams } from 'vscode-languageserver/node';
import { TextDocument } from 'vscode-languageserver-textdocument';
import { SemanticAnalyzer } from '../semantic/semanticAnalyzer';

export class SignatureHelpProvider
{
    constructor(private semanticAnalyzer: SemanticAnalyzer) {}

    provideSignatureHelp(params: SignatureHelpParams, document: TextDocument): SignatureHelp | null
    {
        const line = params.position.line;
        const character = params.position.character;
        const text = document.getText();
        const lines = text.split('\n');

        if (line >= lines.length) return null;

        const lineText = lines[line].substring(0, character);
        const functionCall = this.extractFunctionCall(lineText);

        if (!functionCall) return null;

        const funcSignature = this.semanticAnalyzer.getFunction(functionCall.name);
        if (!funcSignature) return null;

        const parameters: ParameterInformation[] = funcSignature.parameters.map(param =>
        {
            const dimStr = param.dimensions && param.dimensions.length > 0
                ? `[${param.dimensions.join('][')}]`
                : '';
            return {
                label: `${param.name}: ${param.type}${dimStr}`,
                documentation: `Parameter ${param.name} of type ${param.type}${dimStr}`
            };
        });

        const signatureInfo: SignatureInformation =
        {
            label: this.formatSignature(funcSignature),
            documentation: `Function ${funcSignature.name}`,
            parameters,
            activeParameter: functionCall.activeParameter
        };

        return {
            signatures: [signatureInfo],
            activeSignature: 0,
            activeParameter: functionCall.activeParameter
        };
    }

    private extractFunctionCall(lineText: string): { name: string; activeParameter: number } | null
    {
        const match = lineText.match(/([a-zA-Z_][a-zA-Z0-9_]*)\s*\(([^)]*)$/);
        if (!match) return null;

        const functionName = match[1];
        const argsText = match[2];

        const commaCount = (argsText.match(/,/g) || []).length;

        return {
            name: functionName,
            activeParameter: commaCount
        };
    }

    private formatSignature(signature: any): string
    {
        const params = signature.parameters.map((p: any) =>
        {
            const dimStr = p.dimensions && p.dimensions.length > 0
                ? `[${p.dimensions.join('][')}]`
                : '';
            return `${p.name}: ${p.type}${dimStr}`;
        }).join(', ');
        return `${signature.name}(${params}): ${signature.returnType}`;
    }
}
