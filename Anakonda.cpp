#include <iostream>
#include <string>
#include <variant>
#include <map>
#include <cctype>
#include <stdexcept>
#include <vector>


/*
    Mini interpreter with:
        - Arithmetic expressions
        - Variables (int, string)
        - if/else, for loops
        - print statements

    Recursive descent parser for a small script language.
*/


using namespace std;


// -----------------------------------
//  TOKEN DEFINITIONS
// -----------------------------------


enum class TokenType {
    NUMBER, PLUS, MINUS, MULT, DIV,
    LPAREN, RPAREN,
    IDENTIFIER,
    LET, ASSIGN, PRINT,
    IF, ELSE,
    FOR,
    LBRACE, RBRACE,
    SEMICOLON,
    LT, GT, EQEQ,
    END
};

struct Token {
    TokenType type;
    string value;
    Token(TokenType t = TokenType::END, const string& v = "") : type(t), value(v) {}
};


// -----------------------------------
//  VARIABLE DEFINITION
// -----------------------------------


class Variable {
private:
    variant<int, string> value;
public:
    Variable(int v = 0) : value(v) {}
    Variable(const string& v) : value(v) {}

    // Supported operators
    Variable operator+(const Variable& other) const {
        if (holds_alternative<int>(value) && holds_alternative<int>(other.value))
            return Variable(get<int>(value) + get<int>(other.value));
        if (holds_alternative<string>(value) && holds_alternative<string>(other.value))
            return Variable(get<string>(value) + get<string>(other.value));
        throw runtime_error("Unsupported + operation on different types");
    }
    Variable operator-(const Variable& other) const {
        if (holds_alternative<int>(value) && holds_alternative<int>(other.value))
            return Variable(get<int>(value) - get<int>(other.value));
        throw runtime_error("Unsupported - operation");
    }
    Variable operator*(const Variable& other) const {
        if (holds_alternative<int>(value) && holds_alternative<int>(other.value))
            return Variable(get<int>(value) * get<int>(other.value));
        throw runtime_error("Unsupported * operation");
    }
    Variable operator/(const Variable& other) const {
        if (holds_alternative<int>(value) && holds_alternative<int>(other.value)) {
            if (get<int>(other.value) == 0)
                throw runtime_error("Division by zero");
            return Variable(get<int>(value) / get<int>(other.value));
        }
        throw runtime_error("Unsupported / operation");
    }
    bool operator==(const Variable& other) const {
        if (holds_alternative<int>(value) && holds_alternative<int>(other.value))
            return get<int>(value) == get<int>(other.value);
        if (holds_alternative<string>(value) && holds_alternative<string>(other.value))
            return get<string>(value) == get<string>(other.value);
        return false;
    }
    friend ostream& operator<<(ostream& os, const Variable& var) {
        if (holds_alternative<int>(var.value))
            os << get<int>(var.value);
        else
            os << get<string>(var.value);
        return os;
    }
    int asInt() const {
        if (holds_alternative<int>(value))
            return get<int>(value);
        throw runtime_error("Variable is not an int");
    }
};


// -----------------------------------
//  LEXER
// -----------------------------------


class Lexer {
public:
    string text;
    size_t pos;
    char current_char;

    Lexer(const string& input = "") : text(input), pos(0), current_char('\0') {
        current_char = text.empty() ? '\0' : text[0];
    }
    void advance() {
        pos++;
        current_char = (pos < text.size()) ? text[pos] : '\0';
    }
    void skip_whitespace() {
        while (current_char != '\0' && isspace(static_cast<unsigned char>(current_char)))
            advance();
    }
    string integer() {
        string result;
        while (current_char != '\0' && isdigit(static_cast<unsigned char>(current_char))) {
            result += current_char;
            advance();
        }
        return result;
    }
    string identifier() {
        string result;
        while (current_char != '\0' && (isalnum(static_cast<unsigned char>(current_char)) || current_char == '_')) {
            result += current_char;
            advance();
        }
        return result;
    }
    Token get_next_token() {
        while (current_char != '\0') {
            if (isspace(static_cast<unsigned char>(current_char))) { skip_whitespace(); continue; }
            if (isdigit(static_cast<unsigned char>(current_char)))
                return Token(TokenType::NUMBER, integer());
            if (isalpha(static_cast<unsigned char>(current_char)) || current_char == '_') {
                string id = identifier();
                if (id == "let") return Token(TokenType::LET, id);
                if (id == "print") return Token(TokenType::PRINT, id);
                if (id == "if") return Token(TokenType::IF, id);
                if (id == "else") return Token(TokenType::ELSE, id);
                if (id == "for") return Token(TokenType::FOR, id);
                return Token(TokenType::IDENTIFIER, id);
            }
            switch (current_char) {
                case '+': advance(); return Token(TokenType::PLUS, "+");
                case '-': advance(); return Token(TokenType::MINUS, "-");
                case '*': advance(); return Token(TokenType::MULT, "*");
                case '/': advance(); return Token(TokenType::DIV, "/");
                case '(': advance(); return Token(TokenType::LPAREN, "(");
                case ')': advance(); return Token(TokenType::RPAREN, ")");
                case '{': advance(); return Token(TokenType::LBRACE, "{");
                case '}': advance(); return Token(TokenType::RBRACE, "}");
                case ';': advance(); return Token(TokenType::SEMICOLON, ";");
                case '<': advance(); return Token(TokenType::LT, "<");
                case '>': advance(); return Token(TokenType::GT, ">");
                case '=':
                    advance();
                    if (current_char == '=') {
                        advance();
                        return Token(TokenType::EQEQ, "==");
                    }
                    return Token(TokenType::ASSIGN, "=");
                default:
                    throw runtime_error("Invalid character: " + string(1, current_char));
            }
        }
        return Token(TokenType::END, "");
    }
};


// -----------------------------------
//  PARSER / INTERPRETER
// -----------------------------------


class Parser {
public:
    Lexer lexer;
    Token current_token;
    map<string, Variable> variables;

    Parser(const Lexer& lex) : lexer(lex), current_token(lexer.get_next_token()) {}

    // Accepts and moves to next token, else error
    void eat(TokenType type) {
        if (current_token.type == type)
            current_token = lexer.get_next_token();
        else
            throw runtime_error("Unexpected token: " + current_token.value + " expected different token");
    }

    // Parses numbers, identifiers, or parenthesized expression
    Variable factor() {
        Token token = current_token;
        if (token.type == TokenType::NUMBER) {
            eat(TokenType::NUMBER);
            return Variable(stoi(token.value));
        }
        if (token.type == TokenType::IDENTIFIER) {
            eat(TokenType::IDENTIFIER);
            if (variables.count(token.value))
                return variables[token.value];
            throw runtime_error("Undefined variable: " + token.value);
        }
        if (token.type == TokenType::LPAREN) {
            eat(TokenType::LPAREN);
            Variable result = expr();
            eat(TokenType::RPAREN);
            return result;
        }
        throw runtime_error("Invalid factor: " + token.value);
    }

    // Handles multiplication/division
    Variable term() {
        Variable result = factor();
        while (current_token.type == TokenType::MULT || current_token.type == TokenType::DIV) {
            if (current_token.type == TokenType::MULT) {
                eat(TokenType::MULT);
                result = result * factor();
            } else {
                eat(TokenType::DIV);
                Variable divisor = factor();
                result = result / divisor;
            }
        }
        return result;
    }

    // Handles addition/subtraction
    Variable add_sub() {
        Variable result = term();
        while (current_token.type == TokenType::PLUS || current_token.type == TokenType::MINUS) {
            if (current_token.type == TokenType::PLUS) {
                eat(TokenType::PLUS);
                result = result + term();
            } else {
                eat(TokenType::MINUS);
                result = result - term();
            }
        }
        return result;
    }

    // Supports <, >, == comparisons
    Variable expr() {
        Variable left = add_sub();
        if (current_token.type == TokenType::LT || current_token.type == TokenType::GT || current_token.type == TokenType::EQEQ) {
            TokenType op = current_token.type;
            eat(op);
            Variable right = add_sub();
            int result = 0;
            if (op == TokenType::LT)
                result = left.asInt() < right.asInt();
            else if (op == TokenType::GT)
                result = left.asInt() > right.asInt();
            else if (op == TokenType::EQEQ)
                result = left == right;
            return Variable(result);
        }
        return left;
    }

    // Executes { ... } block with local scope
    void parseBlock() {
        eat(TokenType::LBRACE);
        map<string, Variable> local_vars = variables;
        while (current_token.type != TokenType::RBRACE) {
            statement(local_vars);
        }
        eat(TokenType::RBRACE);
    }

    // Skips { ... } block (for if/else skip logic)
    void skipBlock() {
        eat(TokenType::LBRACE);
        int braceCount = 1;
        while (braceCount > 0) {
            if (current_token.type == TokenType::LBRACE) braceCount++;
            else if (current_token.type == TokenType::RBRACE) braceCount--;
            current_token = lexer.get_next_token();
            if (current_token.type == TokenType::END && braceCount > 0)
                throw runtime_error("Unexpected end of input while skipping block");
        }
    }

    // Statement with local variable map for scoping
    void statement(map<string, Variable>& local_vars) {
        // FOR loop: manually collect tokens for each section
        if (current_token.type == TokenType::FOR) {
            eat(TokenType::FOR);
            eat(TokenType::LPAREN);

            // Parse init statement in local_vars scope
            statement(local_vars);

            // Save the names of all variables present before the loop
            vector<string> outer_var_names;
            for (const auto& kv : local_vars)
                outer_var_names.push_back(kv.first);

            // Condition tokens
            vector<Token> cond_tokens;
            while (current_token.type != TokenType::SEMICOLON) {
                cond_tokens.push_back(current_token);
                current_token = lexer.get_next_token();
            }
            eat(TokenType::SEMICOLON);

            // Increment tokens
            vector<Token> incr_tokens;
            while (current_token.type != TokenType::RPAREN) {
                incr_tokens.push_back(current_token);
                current_token = lexer.get_next_token();
            }
            eat(TokenType::RPAREN);

            // Parse body tokens excluding braces
            eat(TokenType::LBRACE);
            vector<Token> body_tokens;
            int brace_depth = 0;
            while (!(current_token.type == TokenType::RBRACE && brace_depth == 0)) {
                if (current_token.type == TokenType::LBRACE) brace_depth++;
                else if (current_token.type == TokenType::RBRACE) brace_depth--;
                body_tokens.push_back(current_token);
                current_token = lexer.get_next_token();
            }
            eat(TokenType::RBRACE);

            // Loop starts here
            while (true) {
                // Condition evaluation
                string cond_str;
                for (auto& t : cond_tokens) cond_str += t.value + " ";
                Lexer cond_lex(cond_str);
                Parser cond_parser(cond_lex);
                cond_parser.variables = local_vars;
                Variable cond_val = cond_parser.expr();
                if (cond_val.asInt() == 0)
                    break;

                // Body execution
                string body_str;
                for (auto& t : body_tokens) body_str += t.value + " ";
                Lexer body_lex(body_str);
                Parser body_parser(body_lex);
                body_parser.variables = local_vars;
                body_parser.parse();

                // Increment execution
                string incr_str;
                for (auto& t : incr_tokens) incr_str += t.value + " ";
                Lexer incr_lex(incr_str);
                Parser incr_parser(incr_lex);
                incr_parser.variables = local_vars;
                incr_parser.statement(local_vars);
            }
        }

        // IF / ELSE logic with block skipping
        else if (current_token.type == TokenType::IF) {
            eat(TokenType::IF);
            eat(TokenType::LPAREN);
            Variable condition = expr();
            eat(TokenType::RPAREN);
            if (condition.asInt() != 0) {
                parseBlock(); // execute if block
            } else {
                skipBlock(); // skip if block
            }
            // Optional ELSE branch
            if (current_token.type == TokenType::ELSE) {
                eat(TokenType::ELSE);
                if (condition.asInt() == 0) {
                    parseBlock();
                } else {
                    skipBlock();
                }
            }
        }
        // Variable declaration
        else if (current_token.type == TokenType::LET) {
            eat(TokenType::LET);
            string var_name = current_token.value;
            eat(TokenType::IDENTIFIER);
            eat(TokenType::ASSIGN);
            Variable value = expr();
            local_vars[var_name] = value;
            if (current_token.type == TokenType::SEMICOLON)
                eat(TokenType::SEMICOLON);
        }
        // Print statement
        else if (current_token.type == TokenType::PRINT) {
            eat(TokenType::PRINT);
            Variable value = expr();
            cout << value << endl;
            if (current_token.type == TokenType::SEMICOLON)
                eat(TokenType::SEMICOLON);
        }
        else {
            throw runtime_error("Unknown statement in block: " + current_token.value);
        }
    }

    // Call statement for global scope
    void statement() {
        statement(variables);
    }

    // Parse and execute all statements
    void parse() {
        while (current_token.type != TokenType::END)
            statement();
    }
};


// -----------------------------------
//  MAIN FUNCTION
// -----------------------------------


int main() {
    cout << "Enter your script (end with Ctrl+D):" << endl;

    string input, script;
    while (getline(cin, input))
        script += input + "\n";

    Lexer lexer(script);
    Parser parser(lexer);

    try {
        parser.parse();
    }
    catch (const exception& ex) {
        cout << "Error: " << ex.what() << endl;
    }
    return 0;
}


/*
    HOW TO RUN
    -----------
    1. Save as .cpp, compile and run.
    2. Enter script, end input with EOF (Ctrl+D in terminal).
    3. Supported features:
        - let x = 5;
        - print x;
        - if (x < 10) { print 123; } else { print 456; }
        - for (let i = 0; i < 5; i = i + 1) { print i; }
*/
