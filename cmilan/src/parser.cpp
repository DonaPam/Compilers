#include "parser.h"
#include <sstream>

void Parser::parse()
{
    program();

    if (!error_) {
        codegen_->flush();
    }
}

void Parser::program()
{
    mustBe(T_BEGIN);
    statementList();
    mustBe(T_END);

    codegen_->emit(STOP);
}

void Parser::statementList()
{
    while (true) {

        // Fin de bloc
        if (see(T_END) || see(T_OD) || see(T_ELSE) || see(T_FI)) {
            break;
        }

        statement();

        // ';' optionnel avant END/OD/ELSE/FI
        if (see(T_SEMICOLON)) {
            next();
        }
        else if (!see(T_END) && !see(T_OD)
            && !see(T_ELSE) && !see(T_FI)) {

            reportError("';' expected");
            break;
        }
    }
}

void Parser::statement()
{
    //
    // LIST declaration
    //
    if (see(T_LIST)) {

        next(); // consomme LIST

        if (!see(T_IDENTIFIER)) {
            reportError("identifier expected");
            return;
        }

        string varName = scanner_->getStringValue();
        mustBe(T_IDENTIFIER);

        findOrAddVariable(varName);
        return;
    }

    //
    // Assignment
    //
    if (see(T_IDENTIFIER)) {

        string varName = scanner_->getStringValue();
        int varAddress = findOrAddVariable(varName);

        mustBe(T_IDENTIFIER);
        mustBe(T_ASSIGN);

        // NIL
        if (see(T_NIL)) {

            next();

            codegen_->emit(PUSH, 0);
            codegen_->emit(STORE, varAddress);
        }
        else {

            expression();
            codegen_->emit(STORE, varAddress);
        }

        return;
    }

    //
    // IF
    //
    if (match(T_IF)) {

        relation();

        int jumpNoAddress = codegen_->reserve();

        mustBe(T_THEN);

        statementList();

        if (match(T_ELSE)) {

            int jumpAddress = codegen_->reserve();

            codegen_->emitAt(
                jumpNoAddress,
                JUMP_NO,
                codegen_->getCurrentAddress()
            );

            statementList();

            codegen_->emitAt(
                jumpAddress,
                JUMP,
                codegen_->getCurrentAddress()
            );
        }
        else {

            codegen_->emitAt(
                jumpNoAddress,
                JUMP_NO,
                codegen_->getCurrentAddress()
            );
        }

        mustBe(T_FI);

        return;
    }

    //
    // WHILE
    //
    if (match(T_WHILE)) {

        int conditionAddress = codegen_->getCurrentAddress();

        relation();

        int jumpNoAddress = codegen_->reserve();

        mustBe(T_DO);

        statementList();

        mustBe(T_OD);

        codegen_->emit(JUMP, conditionAddress);

        codegen_->emitAt(
            jumpNoAddress,
            JUMP_NO,
            codegen_->getCurrentAddress()
        );

        return;
    }

    //
    // WRITE
    //
    if (match(T_WRITE)) {

        mustBe(T_LPAREN);

        expression();

        mustBe(T_RPAREN);

        codegen_->emit(PRINT);

        return;
    }

    reportError("statement expected.");
}

void Parser::expression()
{
    term();

    while (see(T_ADDOP)) {

        Arithmetic op = scanner_->getArithmeticValue();

        next();

        term();

        if (op == A_PLUS) {
            codegen_->emit(ADD);
        }
        else {
            codegen_->emit(SUB);
        }
    }
}

void Parser::term()
{
    factor();

    while (see(T_MULOP)) {

        Arithmetic op = scanner_->getArithmeticValue();

        next();

        factor();

        if (op == A_MULTIPLY) {
            codegen_->emit(MULT);
        }
        else {
            codegen_->emit(DIV);
        }
    }
}

void Parser::factor()
{
    //
    // CAR(factor)   -- FIX: accepte un factor complet, pas juste un identifiant
    //
    if (see(T_CAR)) {

        next();

        mustBe(T_LPAREN);

        factor(); // permet CAR(CDR(l)), CAR(CONS(...)), etc.

        codegen_->emit(CAR);

        mustBe(T_RPAREN);

        return;
    }

    //
    // CDR(factor)   -- FIX: idem
    //
    if (see(T_CDR)) {

        next();

        mustBe(T_LPAREN);

        factor(); // permet CDR(CDR(l)), etc.

        codegen_->emit(CDR);

        mustBe(T_RPAREN);

        return;
    }

    //
    // NULL(list)
    //
    if (see(T_NULL)) {

        next();

        mustBe(T_LPAREN);

        if (!see(T_IDENTIFIER)) {
            reportError("identifier expected");
            return;
        }

        string listName = scanner_->getStringValue();
        int addr = findOrAddVariable(listName);

        mustBe(T_IDENTIFIER);

        codegen_->emit(LOAD, addr);
        codegen_->emit(ISNIL);

        mustBe(T_RPAREN);

        return;
    }

    //
    // CONS(value, list)
    //
    if (see(T_CONS)) {

        next();

        mustBe(T_LPAREN);

        // premier argument
        expression();

        mustBe(T_COMMA);

        // second argument
        expression();

        mustBe(T_RPAREN);

        codegen_->emit(CONS);

        return;
    }

    //
    // Number
    //
    if (see(T_NUMBER)) {

        int value = scanner_->getIntValue();

        next();

        codegen_->emit(PUSH, value);

        return;
    }

    //
    // NIL
    //
    if (see(T_NIL)) {

        next();

        codegen_->emit(PUSH, 0);

        return;
    }

    //
    // Variable
    //
    if (see(T_IDENTIFIER)) {

        int varAddress =
            findOrAddVariable(scanner_->getStringValue());

        next();

        codegen_->emit(LOAD, varAddress);

        return;
    }

    //
    // Unary minus
    //
    if (see(T_ADDOP)
        && scanner_->getArithmeticValue() == A_MINUS) {

        next();

        factor();

        codegen_->emit(INVERT);

        return;
    }

    //
    // ( expression )
    //
    if (match(T_LPAREN)) {

        expression();

        mustBe(T_RPAREN);

        return;
    }

    //
    // READ
    //
    if (match(T_READ)) {

        codegen_->emit(INPUT);

        return;
    }

    reportError("expression expected.");
}

void Parser::relation()
{
    expression();

    // FIX: le comparateur est optionnel.
    // Si NULL(l) ou une expression booleenne est utilisee seule
    // (ex: IF NULL(l) THEN, WHILE NULL(l) = 0 DO),
    // la valeur laissee sur la pile sert directement de condition.
    if (see(T_CMP)) {

        Cmp cmp = scanner_->getCmpValue();

        next();

        expression();

        switch (cmp) {

        case C_EQ:
            codegen_->emit(COMPARE, 0);
            break;

        case C_NE:
            codegen_->emit(COMPARE, 1);
            break;

        case C_LT:
            codegen_->emit(COMPARE, 2);
            break;

        case C_GT:
            codegen_->emit(COMPARE, 3);
            break;

        case C_LE:
            codegen_->emit(COMPARE, 4);
            break;

        case C_GE:
            codegen_->emit(COMPARE, 5);
            break;
        }
    }
    // Pas d'erreur si pas de comparateur :
    // l'expression elle-meme est la condition (ex: NULL(l) retourne 0 ou 1).
}

int Parser::findOrAddVariable(const string& var)
{
    VarTable::iterator it = variables_.find(var);

    if (it == variables_.end()) {

        variables_[var] = lastVar_;

        return lastVar_++;
    }
    else {

        return it->second;
    }
}

void Parser::mustBe(Token t)
{
    if (!match(t)) {

        error_ = true;

        std::ostringstream msg;

        msg << tokenToString(scanner_->token())
            << " found while "
            << tokenToString(t)
            << " expected.";

        reportError(msg.str());

        recover(t);
    }
}

void Parser::recover(Token t)
{
    while (!see(t) && !see(T_EOF)) {
        next();
    }

    if (see(t)) {
        next();
    }
}