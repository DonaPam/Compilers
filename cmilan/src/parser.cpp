#include "parser.h"
#include <sstream>

//Выполняем синтаксический разбор блока program. Если во время разбора не обнаруживаем 
//никаких ошибок, то выводим последовательность команд стек-машины
void Parser::parse()
{
	program(); 
	if(!error_) {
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
	statement();

	while (match(T_SEMICOLON)) {

		if (see(T_END) ||
			see(T_OD) ||
			see(T_ELSE) ||
			see(T_FI))
		{
			break;
		}

		statement();
	}
}

void Parser::statement()
{
	cout << "statement() - current token: " << tokenToString(scanner_->token()) << endl;
	// Если встречаем переменную, то запоминаем ее адрес или добавляем новую если не встретили. 
	// Следующей лексемой должно быть присваивание. Затем идет блок expression, который возвращает значение на вершину стека.
	// Записываем это значение по адресу нашей переменной
	// Déclaration d'une variable de type LIST
	if (match(T_LIST)) {

		string varName = scanner_->getStringValue();

		mustBe(T_IDENTIFIER);

		findOrAddVariable(varName);

		return;
	}
	else if (see(T_IDENTIFIER)) {
		string varName = scanner_->getStringValue();
		int varAddress = findOrAddVariable(varName);
		next();
		mustBe(T_ASSIGN);

		// Vérifier si c'est NIL
		if (see(T_NIL)) {
			next();
			codegen_->emit(PUSH, 0);  // NIL = 0
			codegen_->emit(STORE, varAddress);
		}
		// Vérifier si c'est CONS(...)
		else if (see(T_CONS)) {
			next();
			mustBe(T_LPAREN);
			expression();  // valeur à insérer
			mustBe(T_COMMA);
			string listName = scanner_->getStringValue();
			mustBe(T_IDENTIFIER);
			int listAddr = findOrAddVariable(listName);
			codegen_->emit(LOAD, listAddr);  // charge la liste existante
			mustBe(T_RPAREN);
			codegen_->emit(CONS);
			codegen_->emit(STORE, varAddress);
		}
		else {
			expression();
			codegen_->emit(STORE, varAddress);
		}
	}
	// Если встретили IF, то затем должно следовать условие. На вершине стека лежит 1 или 0 в зависимости от выполнения условия.
	// Затем зарезервируем место для условного перехода JUMP_NO к блоку ELSE (переход в случае ложного условия). Адрес перехода
	// станет известным только после того, как будет сгенерирован код для блока THEN.
	else if(match(T_IF)) {
		relation();
		
		int jumpNoAddress = codegen_->reserve();

		mustBe(T_THEN);
		statementList();
		if(match(T_ELSE)) {
		//Если есть блок ELSE, то чтобы не выполнять его в случае выполнения THEN, 
		//зарезервируем место для команды JUMP в конец этого блока
			int jumpAddress = codegen_->reserve();
		//Заполним зарезервированное место после проверки условия инструкцией перехода в начало блока ELSE.
			codegen_->emitAt(jumpNoAddress, JUMP_NO, codegen_->getCurrentAddress());
			statementList();
		//Заполним второй адрес инструкцией перехода в конец условного блока ELSE.
			codegen_->emitAt(jumpAddress, JUMP, codegen_->getCurrentAddress());
		}
		else {
		//Если блок ELSE отсутствует, то в зарезервированный адрес после проверки условия будет записана
		//инструкция условного перехода в конец оператора IF...THEN
			codegen_->emitAt(jumpNoAddress, JUMP_NO, codegen_->getCurrentAddress());
		}

		mustBe(T_FI);
	}

	else if(match(T_WHILE)) {
		//запоминаем адрес начала проверки условия.
		int conditionAddress = codegen_->getCurrentAddress();
		relation();
		//резервируем место под инструкцию условного перехода для выхода из цикла.
		int jumpNoAddress = codegen_->reserve();
		mustBe(T_DO);
		statementList();
		mustBe(T_OD);
		//переходим по адресу проверки условия
		codegen_->emit(JUMP, conditionAddress);
		//заполняем зарезервированный адрес инструкцией условного перехода на следующий за циклом оператор.
		codegen_->emitAt(jumpNoAddress, JUMP_NO, codegen_->getCurrentAddress());
	}
	else if(match(T_WRITE)) {
		mustBe(T_LPAREN);
		expression();
		mustBe(T_RPAREN);
		codegen_->emit(PRINT);
	}
	else {
		reportError("statement expected.");
	}
}

void Parser::expression()
{

	 /*
         Арифметическое выражение описывается следующими правилами: <expression> -> <term> | <term> + <term> | <term> - <term>
         При разборе сначала смотрим первый терм, затем анализируем очередной символ. Если это '+' или '-', 
		 удаляем его из потока и разбираем очередное слагаемое (вычитаемое). Повторяем проверку и разбор очередного 
		 терма, пока не встретим за термом символ, отличный от '+' и '-'
     */

	term();
	while(see(T_ADDOP)) {
		Arithmetic op = scanner_->getArithmeticValue();
		next();
		term();

		if(op == A_PLUS) {
			codegen_->emit(ADD);
		}
		else {
			codegen_->emit(SUB);
		}
	}
}

void Parser::term()
{
	 /*  
		 Терм описывается следующими правилами: <expression> -> <factor> | <factor> + <factor> | <factor> - <factor>
         При разборе сначала смотрим первый множитель, затем анализируем очередной символ. Если это '*' или '/', 
		 удаляем его из потока и разбираем очередное слагаемое (вычитаемое). Повторяем проверку и разбор очередного 
		 множителя, пока не встретим за ним символ, отличный от '*' и '/' 
	*/
	factor();
	while(see(T_MULOP)) {
		Arithmetic op = scanner_->getArithmeticValue();
		next();
		factor();

		if(op == A_MULTIPLY) {
			codegen_->emit(MULT);
		}
		else {
			codegen_->emit(DIV);
		}
	}
}

void Parser::factor()
{
	// CAR(list)
	if (match(T_CAR)) {
		mustBe(T_LPAREN);

		string listName = scanner_->getStringValue();
		mustBe(T_IDENTIFIER);

		int addr = findOrAddVariable(listName);

		codegen_->emit(LOAD, addr);
		codegen_->emit(CAR);

		mustBe(T_RPAREN);
	}

	// CDR(list)
	else if (match(T_CDR)) {
		mustBe(T_LPAREN);

		string listName = scanner_->getStringValue();
		mustBe(T_IDENTIFIER);

		int addr = findOrAddVariable(listName);

		codegen_->emit(LOAD, addr);
		codegen_->emit(CDR);

		mustBe(T_RPAREN);
	}

	// NULL(list)
	else if (match(T_NULL)) {
		mustBe(T_LPAREN);

		string listName = scanner_->getStringValue();
		mustBe(T_IDENTIFIER);

		int addr = findOrAddVariable(listName);

		codegen_->emit(LOAD, addr);
		codegen_->emit(ISNIL);

		mustBe(T_RPAREN);
	}

	else if (see(T_NUMBER)) {
		int value = scanner_->getIntValue();
		next();

		codegen_->emit(PUSH, value);
	}

	else if (see(T_IDENTIFIER)) {
		int varAddress = findOrAddVariable(scanner_->getStringValue());

		next();

		codegen_->emit(LOAD, varAddress);
	}

	else if (see(T_ADDOP) &&
		scanner_->getArithmeticValue() == A_MINUS) {

		next();

		factor();

		codegen_->emit(INVERT);
	}

	else if (match(T_LPAREN)) {
		expression();

		mustBe(T_RPAREN);
	}

	else if (match(T_READ)) {
		codegen_->emit(INPUT);
	}

	else {
		reportError("expression expected.");
	}
}
void Parser::relation()
{
	//Условие сравнивает два выражения по какому-либо из знаков. Каждый знак имеет свой номер. В зависимости от 
	//результата сравнения на вершине стека окажется 0 или 1.
	expression();
	if(see(T_CMP)) {
		Cmp cmp = scanner_->getCmpValue();
		next();
		expression();
		switch(cmp) {
			//для знака "=" - номер 0
			case C_EQ:
				codegen_->emit(COMPARE, 0);
				break;
			//для знака "!=" - номер 1
			case C_NE:
				codegen_->emit(COMPARE, 1);
				break;
			//для знака "<" - номер 2
			case C_LT:
				codegen_->emit(COMPARE, 2);
				break;
			//для знака ">" - номер 3
			case C_GT:
				codegen_->emit(COMPARE, 3);
				break;
			//для знака "<=" - номер 4
			case C_LE:
				codegen_->emit(COMPARE, 4);
				break;
			//для знака ">=" - номер 5
			case C_GE:
				codegen_->emit(COMPARE, 5);
				break;
		};
	}
	else {
		reportError("comparison operator expected.");
	}
}

int Parser::findOrAddVariable(const string& var)
{
	VarTable::iterator it = variables_.find(var);
	if(it == variables_.end()) {
		variables_[var] = lastVar_;
		return lastVar_++;
	}
	else {
		return it->second;
	}
}

void Parser::mustBe(Token t)
{
	if(!match(t)) {
		error_ = true;

		// Подготовим сообщение об ошибке
		std::ostringstream msg;
		msg << tokenToString(scanner_->token()) << " found while " << tokenToString(t) << " expected.";
		reportError(msg.str());

		// Попытка восстановления после ошибки.
		recover(t);
	}
}

void Parser::recover(Token t)
{
	while(!see(t) && !see(T_EOF)) {
		next();
	}

	if(see(t)) {
		next();
	}
}
