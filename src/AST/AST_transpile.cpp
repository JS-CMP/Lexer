#include "../../include/AST/AST.hpp"

#include <unordered_map>
#include <unordered_set>

namespace Lexer::AST {

std::ostringstream& Number::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << "JS::Any(" << value << ")";
    return os;
}

std::ostringstream& String::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << "JS::Any(u\"" << value << "\")";
    return os;
}

std::ostringstream& Boolean::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << "JS::Any(" << value << ")";
    return os;
}

std::ostringstream& Null::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << "JS::Any(nullptr)";
    return os;
}

std::ostringstream& Undefined::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << "JS::Any()";
    return os;
}

std::ostringstream& This::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << "thisArg";
    return os;
}


std::ostringstream& RegularExpression::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    std::string pattern = value;
    std::string flags;
    size_t lastSlash = pattern.rfind('/');
    if (lastSlash != std::string::npos && lastSlash > 0) {
        flags = pattern.substr(lastSlash + 1);
        pattern = pattern.substr(1, lastSlash - 1);
    } else if (pattern.size() >= 2 && pattern.front() == '/' && pattern.back() == '/') {
        pattern = pattern.substr(1, pattern.size() - 2);
    }
    os << "JS::Any(JS::InternalObject::create<JS::RegExp>(JS::Any(u\"" << pattern << "\"), JS::Any(u\"" << flags << "\")))";
    return os;
}


std::ostringstream& Array::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << "JS::Any(JS::InternalObject::create<JS::Array>(std::vector<JS::Any>{\n";
    for (size_t i = 0; i < elements.size(); ++i) {
        if (i > 0)
            os << ",\n";
        os << std::string(indent + 4, ' ');
        elements[i]->transpile(os, ctx, indent + 4);
    }
    os << "\n" << std::string(indent, ' ') << "}))";
    return os;
}

std::ostringstream& Object::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << "JS::Any(JS::InternalObject::create<JS::Object>(std::unordered_map<std::u16string, JS::Any>{\n";
    for (size_t i = 0; i < properties.size(); ++i) {
        if (i > 0)
            os << ",\n";
        os << std::string(indent + 4, ' ');
        os << "{u\"" << properties[i].first << "\", ";
        properties[i].second->transpile(os, ctx, indent + 4);
        os << "}";
    }
    os << "\n" << std::string(indent, ' ') << "}))";
    return os;
}

std::ostringstream& Identifier::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    if (!ctx.withObjectStack.empty()) {
        bool isDeclared = false;
        Scope* s = ctx.currentScope;
        while (s) {
            if (s->vars.count(name)) { isDeclared = true; break; }
            s = s->parent;
        }
        if (!isDeclared) {
            static const std::unordered_set<std::string> globals = {
                "Object", "Array", "Function", "String", "Number", "Boolean", "Date", "Error",
                "Math", "JSON", "console", "assert", "global",
                "NaN", "Infinity", "undefined",
                "isNaN", "parseInt", "parseFloat", "isFinite",
                "encodeURI", "decodeURI", "encodeURIComponent", "decodeURIComponent",
            };
            if (globals.count(name)) isDeclared = true;
        }
        std::string fallback = isDeclared ? name : "JS::Any()";
        for (int i = static_cast<int>(ctx.withObjectStack.size()) - 1; i >= 0; i--) {
            os << "(inFunction(JS::Any(u\"" << name << "\"), " << ctx.withObjectStack[i] << ") ? " << ctx.withObjectStack[i] << "[u\"" << name << "\"] : ";
        }
        os << fallback;
        for (size_t i = 0; i < ctx.withObjectStack.size(); i++) {
            os << ")";
        }
        return os;
    }
    os << name;
    return os;
}

std::ostringstream& Grouped::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << "(";
    expression->transpile(os, ctx, indent);
    os << ")";
    return os;
}

std::ostringstream& BinaryExpr::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    static const std::unordered_map<std::string, std::string> opMap = {
        {"===", "strictEq"}, {"!==", "strictNeq"}, {">>>", "URightShift"},
    };
    left->transpile(os, ctx, indent);
    os << " " << (opMap.contains(op) ? opMap.at(op) : op) << " ";
    right->transpile(os, ctx, indent);
    return os;
}

std::ostringstream& AssignementExpr::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    static const std::unordered_map<std::string, std::string> opMap = {
        {">>>=", "URightShift"}, {"<<=", "<<"}, {">>=", ">>"},
        {"+=", "+"}, {"-=", "-"}, {"*=", "*"}, {"/=", "/"}, {"%=", "%"},
        {"&=", "&"}, {"|=", "|"}, {"^=", "^"},
    };
    if (!ctx.withObjectStack.empty()) {
        if (auto* id = dynamic_cast<Identifier*>(left.get())) {
            bool isDeclared = false;
            Scope* s = ctx.currentScope;
            while (s) {
                if (s->vars.count(id->name)) { isDeclared = true; break; }
                s = s->parent;
            }
            if (!isDeclared) {
                static const std::unordered_set<std::string> globals = {
                    "Object", "Array", "Function", "String", "Number", "Boolean", "Date", "Error",
                    "Math", "JSON", "console", "assert", "global",
                    "NaN", "Infinity", "undefined",
                    "isNaN", "parseInt", "parseFloat", "isFinite",
                    "encodeURI", "decodeURI", "encodeURIComponent", "decodeURIComponent",
                };
                if (globals.count(id->name)) isDeclared = true;
            }
            for (int i = static_cast<int>(ctx.withObjectStack.size()) - 1; i >= 0; i--) {
                os << "(inFunction(JS::Any(u\"" << id->name << "\"), " << ctx.withObjectStack[i] << ") ? JS::Any(" << ctx.withObjectStack[i] << "[u\"" << id->name << "\"] = ";
                if (opMap.contains(op)) {
                    os << ctx.withObjectStack[i] << "[u\"" << id->name << "\"] " << opMap.at(op) << " ";
                }
                right->transpile(os, ctx, indent);
                os << ") : ";
            }
            if (isDeclared) {
                os << "(" << id->name << " = ";
                if (opMap.contains(op)) {
                    os << id->name << " " << opMap.at(op) << " ";
                }
                right->transpile(os, ctx, indent);
                os << ")";
            } else {
                os << "JS::Any()";
            }
            for (size_t i = 0; i < ctx.withObjectStack.size(); i++) {
                os << ")";
            }
            return os;
        }
    }
    left->transpile(os, ctx, indent);
    os << " = ";
    if (opMap.contains(op)) {
        left->transpile(os, ctx, indent);
        os << " " << opMap.at(op) << " ";
    }
    right->transpile(os, ctx, indent);
    return os;
}

std::ostringstream& UnaryExpr::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    static const std::unordered_map<std::string, std::string> opMap = {
        {"typeof", "typeOf"}, {"delete", "del"}, {"void", "Void"},
    };
    if (op == "delete" && !ctx.withObjectStack.empty()) {
        if (auto* id = dynamic_cast<Identifier*>(expr.get())) {
            bool isDeclared = false;
            Scope* s = ctx.currentScope;
            while (s) {
                if (s->vars.count(id->name)) { isDeclared = true; break; }
                s = s->parent;
            }
            if (!isDeclared) {
                static const std::unordered_set<std::string> globals = {
                    "Object", "Array", "Function", "String", "Number", "Boolean", "Date", "Error",
                    "Math", "JSON", "console", "assert", "global",
                    "NaN", "Infinity", "undefined",
                    "isNaN", "parseInt", "parseFloat", "isFinite",
                    "encodeURI", "decodeURI", "encodeURIComponent", "decodeURIComponent",
                };
                if (globals.count(id->name)) isDeclared = true;
            }
            for (int i = static_cast<int>(ctx.withObjectStack.size()) - 1; i >= 0; i--) {
                os << "(inFunction(JS::Any(u\"" << id->name << "\"), " << ctx.withObjectStack[i] << ") ? delProperty(" << ctx.withObjectStack[i] << ", JS::Any(u\"" << id->name << "\")) : ";
            }
            os << (isDeclared ? "JS::Any(false)" : "JS::Any()");
            for (size_t i = 0; i < ctx.withObjectStack.size(); i++) {
                os << ")";
            }
            return os;
        }
    }
    if ((op == "++" || op == "--") && !ctx.withObjectStack.empty()) {
        if (auto* id = dynamic_cast<Identifier*>(expr.get())) {
            bool isDeclared = false;
            Scope* s = ctx.currentScope;
            while (s) {
                if (s->vars.count(id->name)) { isDeclared = true; break; }
                s = s->parent;
            }
            if (!isDeclared) {
                static const std::unordered_set<std::string> globals = {
                    "Object", "Array", "Function", "String", "Number", "Boolean", "Date", "Error",
                    "Math", "JSON", "console", "assert", "global",
                    "NaN", "Infinity", "undefined",
                    "isNaN", "parseInt", "parseFloat", "isFinite",
                    "encodeURI", "decodeURI", "encodeURIComponent", "decodeURIComponent",
                };
                if (globals.count(id->name)) isDeclared = true;
            }
            std::string one = "JS::Any(1)";
            std::string op_plus = (op == "++") ? "+" : "-";
            for (int i = static_cast<int>(ctx.withObjectStack.size()) - 1; i >= 0; i--) {
                os << "(inFunction(JS::Any(u\"" << id->name << "\"), " << ctx.withObjectStack[i] << ") ? (" << ctx.withObjectStack[i] << "[u\"" << id->name << "\"] = " << ctx.withObjectStack[i] << "[u\"" << id->name << "\"] " << op_plus << " " << one << ", " << ctx.withObjectStack[i] << "[u\"" << id->name << "\"]" << ") : ";
            }
            if (isDeclared) {
                os << "(" << op << id->name << ", " << id->name << ")";
            } else {
                os << "(JS::Any(), JS::Any())";
            }
            for (size_t i = 0; i < ctx.withObjectStack.size(); i++) {
                os << ")";
            }
            return os;
        }
    }
    if (op == "typeof") {
        os << "typeOf ";
        if (ctx.withObjectStack.empty()) {
            if (auto* id = dynamic_cast<Identifier*>(expr.get())) {
                bool isDeclared = false;
                Scope* s = ctx.currentScope;
                while (s) {
                    if (s->vars.count(id->name)) { isDeclared = true; break; }
                    s = s->parent;
                }
                if (!isDeclared) {
                    static const std::unordered_set<std::string> globals = {
                        "Object", "Array", "Function", "String", "Number", "Boolean", "Date", "Error",
                        "Math", "JSON", "console", "assert", "global",
                        "NaN", "Infinity", "undefined",
                        "isNaN", "parseInt", "parseFloat", "isFinite",
                        "encodeURI", "decodeURI", "encodeURIComponent", "decodeURIComponent",
                    };
                    if (globals.count(id->name)) isDeclared = true;
                }
                if (!isDeclared) {
                    os << "JS::Any()";
                    return os;
                }
            }
        }
        expr->transpile(os, ctx, indent);
        return os;
    }
    if (op == "void")
        os << "(";
    if (op == "delete") {
        os << "del ";
    } else if (opMap.contains(op)) {
        os << opMap.at(op);
    } else {
        os << op;
    }
    expr->transpile(os, ctx, indent);
    if (op == "void")
        os << ")";
    return os;
}

std::ostringstream& PostfixExpr::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    if (!ctx.withObjectStack.empty()) {
        if (auto* id = dynamic_cast<Identifier*>(expr.get())) {
            bool isDeclared = false;
            Scope* s = ctx.currentScope;
            while (s) {
                if (s->vars.count(id->name)) { isDeclared = true; break; }
                s = s->parent;
            }
            if (!isDeclared) {
                static const std::unordered_set<std::string> globals = {
                    "Object", "Array", "Function", "String", "Number", "Boolean", "Date", "Error",
                    "Math", "JSON", "console", "assert", "global",
                    "NaN", "Infinity", "undefined",
                    "isNaN", "parseInt", "parseFloat", "isFinite",
                    "encodeURI", "decodeURI", "encodeURIComponent", "decodeURIComponent",
                };
                if (globals.count(id->name)) isDeclared = true;
            }
            std::string one = "JS::Any(1)";
            std::string plus = (op == "++") ? "+" : "-";
            std::string minus = (op == "++") ? "-" : "+";
            for (int i = static_cast<int>(ctx.withObjectStack.size()) - 1; i >= 0; i--) {
                os << "(inFunction(JS::Any(u\"" << id->name << "\"), " << ctx.withObjectStack[i] << ") ? (" << ctx.withObjectStack[i] << "[u\"" << id->name << "\"] = " << ctx.withObjectStack[i] << "[u\"" << id->name << "\"] " << plus << " " << one << ", " << ctx.withObjectStack[i] << "[u\"" << id->name << "\"] " << minus << " " << one << ") : ";
            }
            if (isDeclared) {
                os << "(" << id->name << op << ")";
            } else {
                os << "(JS::Any(), JS::Any())";
            }
            for (size_t i = 0; i < ctx.withObjectStack.size(); i++) {
                os << ")";
            }
            return os;
        }
    }
    expr->transpile(os, ctx, indent);
    os << op;
    return os;
}

std::ostringstream& ConditionalExpr::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    condition->transpile(os, ctx, indent);
    os << " ? ";
    trueExpr->transpile(os, ctx, indent);
    os << " : ";
    falseExpr->transpile(os, ctx, indent);
    return os;
}

std::ostringstream& NewExpr::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << "NEW(";
    callee->transpile(os, ctx, indent);
    if (arguments.empty()) {
        os << ")";
        return os;
    }
    os << ", ";
    for (size_t i = 0; i < arguments.size(); ++i) {
        if (i > 0)
            os << ", ";
        arguments[i]->transpile(os, ctx, indent);
    }
    os << ")";
    return os;
}

std::ostringstream& MemberExpr::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    object->transpile(os, ctx, indent);
    if (computed) {
        std::string identifier = dynamic_cast<Identifier*>(property.get()) ? dynamic_cast<Identifier*>(property.get())->name : "";
        os << "[u\"" << identifier << "\"]";
    } else {
        os << "[";
        property->transpile(os, ctx, indent);
        os << "]";
    }
    return os;
}

std::ostringstream& CallExpr::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    if (!ctx.withObjectStack.empty()) {
        if (auto* id = dynamic_cast<Identifier*>(callee.get())) {
            bool isDeclared = false;
            Scope* s = ctx.currentScope;
            while (s) {
                if (s->vars.count(id->name)) { isDeclared = true; break; }
                s = s->parent;
            }
            if (!isDeclared) {
                static const std::unordered_set<std::string> globals = {
                    "Object", "Array", "Function", "String", "Number", "Boolean", "Date", "Error",
                    "Math", "JSON", "console", "assert", "global",
                    "NaN", "Infinity", "undefined",
                    "isNaN", "parseInt", "parseFloat", "isFinite",
                    "encodeURI", "decodeURI", "encodeURIComponent", "decodeURIComponent",
                };
                if (globals.count(id->name)) isDeclared = true;
            }
            std::string fallback = isDeclared ? id->name : "JS::Any()";
            for (int i = static_cast<int>(ctx.withObjectStack.size()) - 1; i >= 0; i--) {
                os << "(inFunction(JS::Any(u\"" << id->name << "\"), " << ctx.withObjectStack[i] << ") ? " << ctx.withObjectStack[i] << "[u\"" << id->name << "\"](";
                for (size_t ai = 0; ai < arguments.size(); ++ai) {
                    if (ai > 0) os << ", ";
                    arguments[ai]->transpile(os, ctx, indent);
                }
                os << ") : ";
            }
            os << fallback << "(";
            for (size_t ai = 0; ai < arguments.size(); ++ai) {
                if (ai > 0) os << ", ";
                arguments[ai]->transpile(os, ctx, indent);
            }
            os << ")";
            for (size_t i = 0; i < ctx.withObjectStack.size(); i++) {
                os << ")";
            }
            return os;
        }
    }
    callee->transpile(os, ctx, indent);
    os << "(";
    for (size_t i = 0; i < arguments.size(); ++i) {
        if (i > 0)
            os << ", ";
        arguments[i]->transpile(os, ctx, indent);
    }
    os << ")";
    return os;
}

std::ostringstream& FunctionExpr::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << "JS::Any(JS::InternalObject::create<JS::Function>([&](const JS::Any &thisArg, const JS::Any &arguments) -> JS::Any {\n";
    for (size_t i = 0; i < params.size(); i++) {
        os << std::string(indent + 4, ' ') << "JS::Any " << params[i] << " = arguments[u\"" << i << "\"];\n";
    }
    Scope funcScope;
    funcScope.parent = ctx.currentScope;
    std::ostringstream bodyOs;
    TranspileContext bodyCtx{&funcScope};
    body->transpile(bodyOs, bodyCtx, indent + 4);
    if (!funcScope.order.empty()) {
        os << std::string(indent + 4, ' ') << "JS::Any " << funcScope.emitVars() << ";\n";
    }
    os << bodyOs.str();
    os << std::string(indent + 4, ' ') << "return JS::Any();\n";
    os << std::string(indent, ' ') << "}, " << params.size() << ", u\"" << (name.empty() ? "anonymous" : name) << "\"))";
    return os;
}

// Statement transpile implementations

std::ostringstream& BlockStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << "\n" << std::string(indent, ' ') << "{\n";
    for (const auto& stmt : body) {
        stmt->transpile(os, ctx, indent + 4);
    }
    os << std::string(indent, ' ') << "}\n";
    return os;
}

std::ostringstream& VarDecl::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    ctx.currentScope->declare(name);
    if (init) {
        if (!ctx.withObjectStack.empty()) {
            for (int i = static_cast<int>(ctx.withObjectStack.size()) - 1; i >= 0; i--) {
                os << std::string(indent, ' ') << "(inFunction(JS::Any(u\"" << name << "\"), " << ctx.withObjectStack[i] << ") ? JS::Any(" << ctx.withObjectStack[i] << "[u\"" << name << "\"] = ";
                indent += 4;
            }
            init->transpile(os, ctx, indent);
            for (size_t i = 0; i < ctx.withObjectStack.size(); i++) {
                indent -= 4;
                os << ") : ";
            }
            os << "(" << name << " = ";
            init->transpile(os, ctx, indent);
            os << ")";
            for (size_t i = 0; i < ctx.withObjectStack.size(); i++) {
                os << ")";
            }
            os << ";\n";
        } else {
            os << std::string(indent, ' ') << name << " = ";
            init->transpile(os, ctx, indent);
            os << ";\n";
        }
    }
    return os;
}

std::ostringstream& ExpressionStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << std::string(indent, ' ');
    expression->transpile(os, ctx, indent);
    os << ";\n";
    return os;
}

std::ostringstream& IfStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    // check if else before
    if (os.str().rfind("else") != os.str().size() - 5) {
        os << std::string(indent, ' ');
    }
    os << "if (";
    test->transpile(os, ctx, indent);
    os << ") ";
    consequent->transpile(os, ctx, indent);
    if (alternate) {
        // remove newline before else for better formatting with >>
        if (os.str().back() == '\n') {
            std::string str = os.str();
            str.pop_back();
            os.str("");
            os << str;
        }
        os << " else ";
        alternate->transpile(os, ctx, indent);
    }
    return os;
}

std::ostringstream& WhileStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    std::string continueLabel;
    if (!ctx.currentLoopLabel.empty()) {
        continueLabel = ctx.currentLoopLabel + "_continue";
        ctx.currentLoopLabel.clear();
    }
    os << "while (";
    test->transpile(os, ctx, 0);
    os << ") ";
    if (continueLabel.empty()) {
        body->transpile(os, ctx, indent);
    } else {
        os << "{\n";
        body->transpile(os, ctx, indent + 4);
        os << std::string(indent + 4, ' ') << continueLabel << ": ;\n";
        os << std::string(indent, ' ') << "}\n";
    }
    return os;
}

std::ostringstream& DoWhileStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    std::string continueLabel;
    if (!ctx.currentLoopLabel.empty()) {
        continueLabel = ctx.currentLoopLabel + "_continue";
        ctx.currentLoopLabel.clear();
    }
    os << std::string(indent, ' ') << "do ";
    if (continueLabel.empty()) {
        body->transpile(os, ctx, indent);
    } else {
        os << "{\n";
        body->transpile(os, ctx, indent + 4);
        os << std::string(indent + 4, ' ') << continueLabel << ": ;\n";
        os << std::string(indent, ' ') << "} ";
    }
    os << "while (";
    test->transpile(os, ctx, 0);
    os << ");\n";
    return os;
}

std::ostringstream& ForStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    std::string continueLabel;
    if (!ctx.currentLoopLabel.empty()) {
        continueLabel = ctx.currentLoopLabel + "_continue";
        ctx.currentLoopLabel.clear();
    }

    if (continueLabel.empty()) {
        os << std::string(indent, ' ') << "for (";
        if (init) {
            init->transpile(os, ctx, 0);
        } else {
            os << "; ";
        }
        if (os.str().back() == '\n') {
            std::string str = os.str();
            str.pop_back();
            os.str("");
            os << str << " ";
        }
        if (test) {
            test->transpile(os, ctx, indent);
        }
        os << "; ";
        if (update) {
            update->transpile(os, ctx, indent);
        }
        os << ") ";
        body->transpile(os, ctx, indent);
    } else {
        os << std::string(indent, ' ') << "for (";
        if (init) {
            init->transpile(os, ctx, 0);
        } else {
            os << "; ";
        }
        if (os.str().back() == '\n') {
            std::string str = os.str();
            str.pop_back();
            os.str("");
            os << str << " ";
        }
        if (test) {
            test->transpile(os, ctx, indent);
        }
        os << "; ) {\n";
        body->transpile(os, ctx, indent + 4);
        os << std::string(indent + 4, ' ') << continueLabel << ": ";
        if (update) {
            update->transpile(os, ctx, indent + 4);
        }
        os << ";\n";
        os << std::string(indent, ' ') << "}\n";
    }
    return os;
}

std::ostringstream& ForInStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    // make something like that
    /*
    {
      const _keys = Object.keys(<expr>);

      for (let _i = 0; _i >= _keys.length; ) {
        var <id> = _keys[0];
        <body>
      }
    }

    */

    std::string continueLabel;
    if (!ctx.currentLoopLabel.empty()) {
        continueLabel = ctx.currentLoopLabel + "_continue";
        ctx.currentLoopLabel.clear();
    }

    std::string keysVar = "_js_cmp_keys" + std::to_string(ctx.forInCounter);
    std::string indexVar = "_js_cmp_i" + std::to_string(ctx.forInCounter);
    std::string keysLenVar = "_js_cmp_keys_len" + std::to_string(ctx.forInCounter);
    ctx.forInCounter++;
    os << std::string(indent, ' ') << "{\n";
    os << std::string(indent + 4, ' ') << "// for-in loop transpiled by JS_CMP not optimize for now\n";
    os << std::string(indent + 4, ' ') << "JS::Any " << keysVar << " = JS::Object::keys(Object, JS::Arguments::CreateArgumentsObject(std::vector<JS::Any>{";
    right->transpile(os, ctx, indent + 4);
    os << "}));\n";
    os << std::string(indent + 4, ' ') << "size_t " << keysLenVar << " = static_cast<size_t>(std::get<double>(" << keysVar << "[u\"length\"].getValue()));\n";
    os << std::string(indent + 4, ' ') << "for (size_t " << indexVar << " = 0; " << indexVar << " < " << keysLenVar << "; " << indexVar << "++) ";
    os << "\n"
       << std::string(indent + 4, ' ') << "{\n";
    VarDecl* varDecl;
    if ((varDecl = dynamic_cast<VarDecl*>(left.get()))) {
        os << std::string(indent + 8, ' ') << "JS::Any " << varDecl->name;
    } else {
        left->transpile(os, ctx, indent + 8);
        std::string str = os.str();
        if (str.size() >= 2 && str.substr(str.size() - 2) == ";\n") {
            str.erase(str.size() - 2);
            os.str("");
            os << str;
        }
    }
    os << " = " << keysVar << "[std::to_string(" << indexVar << ")];\n";
    body->transpile(os, ctx, indent + 8);
    if (!continueLabel.empty()) {
        os << std::string(indent + 8, ' ') << continueLabel << ": ;\n";
    }
    os << std::string(indent + 4, ' ') << "}\n";
    os << std::string(indent, ' ') << "}\n";
    return os;
}

std::ostringstream& ContinueStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    if (!label.empty()) {
        for (auto it = ctx.labelStack.rbegin(); it != ctx.labelStack.rend(); ++it) {
            if (*it == label) {
                os << std::string(indent, ' ') << "goto " << label << "_continue;\n";
                return os;
            }
        }
    }
    os << std::string(indent, ' ') << "continue;\n";
    return os;
}

std::ostringstream& BreakStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    if (!label.empty()) {
        for (auto it = ctx.labelStack.rbegin(); it != ctx.labelStack.rend(); ++it) {
            if (*it == label) {
                os << std::string(indent, ' ') << "goto " << label << "_exit;\n";
                return os;
            }
        }
    }
    os << std::string(indent, ' ') << "break;\n";
    return os;
}

std::ostringstream& ReturnStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << std::string(indent, ' ') << "return";
    if (argument) {
        os << " ";
        argument->transpile(os, ctx, indent);
    }
    os << ";\n";
    return os;
}

std::ostringstream& WithStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    std::string withVar = "_js_cmp_with" + std::to_string(ctx.withCounter++);

    os << std::string(indent, ' ') << "{\n";
    os << std::string(indent + 4, ' ') << "JS::Any " << withVar << " = ";
    object->transpile(os, ctx, indent + 4);
    os << ";\n";

    std::string prevWith = ctx.withObjectStack.empty() ? "" : ctx.withObjectStack.back();
    ctx.withObjectStack.push_back(withVar);
    body->transpile(os, ctx, indent + 4);
    ctx.withObjectStack.pop_back();

    os << std::string(indent, ' ') << "}\n";
    return os;
}

std::ostringstream& SwitchStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    std::string swVar = "_js_cmp_sw" + std::to_string(ctx.switchCounter);
    std::string matchVar = "_js_cmp_sw_match" + std::to_string(ctx.switchCounter);
    ctx.switchCounter++;

    int defaultIndex = -1;
    for (size_t i = 0; i < cases.size(); i++) {
        SwitchCaseStmt* cs = dynamic_cast<SwitchCaseStmt*>(cases[i].get());
        if (cs && cs->test == nullptr) {
            defaultIndex = static_cast<int>(i);
            break;
        }
    }

    os << std::string(indent, ' ') << "{\n";
    os << std::string(indent + 4, ' ') << "JS::Any " << swVar << " = ";
    discriminant->transpile(os, ctx, indent + 4);
    os << ";\n";
    os << std::string(indent + 4, ' ') << "int " << matchVar << " = -1;\n";

    for (size_t i = 0; i < cases.size(); i++) {
        SwitchCaseStmt* cs = dynamic_cast<SwitchCaseStmt*>(cases[i].get());
        if (cs && cs->test) {
            os << std::string(indent + 4, ' ') << "if (" << matchVar << " == -1 && " << swVar << " strictEq (";
            cs->test->transpile(os, ctx, indent + 4);
            os << ")) " << matchVar << " = " << i << ";\n";
        }
    }

    if (defaultIndex >= 0) {
        os << std::string(indent + 4, ' ') << "if (" << matchVar << " == -1) " << matchVar << " = " << defaultIndex << ";\n";
    }

    os << std::string(indent + 4, ' ') << "switch (" << matchVar << ") {\n";
    for (size_t i = 0; i < cases.size(); i++) {
        SwitchCaseStmt* cs = dynamic_cast<SwitchCaseStmt*>(cases[i].get());
        if (cs) {
            os << std::string(indent + 8, ' ') << "case " << i << ":\n";
            for (const auto& stmt : cs->consequent) {
                stmt->transpile(os, ctx, indent + 8);
            }
        }
    }
    os << std::string(indent + 4, ' ') << "}\n";
    os << std::string(indent, ' ') << "}\n";
    return os;
}

std::ostringstream& SwitchCaseStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    return os;
}

std::ostringstream& LabeledStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    bool isLoop = dynamic_cast<WhileStmt*>(body.get()) ||
                  dynamic_cast<DoWhileStmt*>(body.get()) ||
                  dynamic_cast<ForStmt*>(body.get()) ||
                  dynamic_cast<ForInStmt*>(body.get());
    std::string savedLoopLabel = ctx.currentLoopLabel;
    if (isLoop) ctx.currentLoopLabel = label;
    ctx.labelStack.push_back(label);
    body->transpile(os, ctx, indent);
    ctx.labelStack.pop_back();
    ctx.currentLoopLabel = savedLoopLabel;
    os << std::string(indent, ' ') << label << "_exit: ;\n";
    return os;
}

std::ostringstream& DebuggerStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << "/* debugger statement not supported - no-op */\n";
    return os;
}

std::ostringstream& EmptyStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    return os;
}

std::ostringstream& ThrowStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    os << std::string(indent, ' ') << "throw ";
    argument->transpile(os, ctx, indent);
    os << ";\n";
    return os;
}

std::ostringstream& TryStmt::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    if (finalizer) {
        os << std::string(indent, ' ') << "{\n";
        os << std::string(indent + 4, ' ') << "FinallyGuard _finally{ [&]() {\n";
        finalizer->transpile(os, ctx, indent + 8);
        os << std::string(indent + 4, ' ') << "}};\n";
        if (handler) {
            os << std::string(indent + 4, ' ') << "try ";
            block->transpile(os, ctx, indent + 4);
            os << std::string(indent + 4, ' ') << " catch (";
            if (!param.empty()) {
                os << "JS::Any& " << param;
            } else {
                os << "...";
            }
            os << ") ";
            handler->transpile(os, ctx, indent + 4);
        } else {
            block->transpile(os, ctx, indent + 4);
        }
        os << std::string(indent, ' ') << "}\n";
    } else {
        os << std::string(indent, ' ') << "try ";
        block->transpile(os, ctx, indent);
        if (handler) {
            os << std::string(indent, ' ') << " catch (";
            if (!param.empty()) {
                os << "JS::Any& " << param;
            } else {
                os << "...";
            }
            os << ") ";
            handler->transpile(os, ctx, indent);
        }
    }
    return os;
}

std::ostringstream& FunctionDecl::transpile(std::ostringstream& os, TranspileContext& ctx, size_t indent) const {
    ctx.currentScope->declare(name);
    os << std::string(indent, ' ') << name << " = JS::Any(JS::InternalObject::create<JS::Function>([&](const JS::Any &thisArg, const JS::Any &arguments) -> JS::Any {\n";
    for (size_t i = 0; i < params.size(); i++) {
        os << std::string(indent + 4, ' ') << "JS::Any " << params[i] << " = arguments[u\"" << i << "\"];\n";
    }
    Scope funcScope;
    funcScope.parent = ctx.currentScope;
    std::ostringstream bodyOs;
    TranspileContext bodyCtx{&funcScope};
    body->transpile(bodyOs, bodyCtx, indent + 4);
    if (!funcScope.order.empty()) {
        os << std::string(indent + 4, ' ') << "JS::Any " << funcScope.emitVars() << ";\n";
    }
    os << bodyOs.str();
    os << std::string(indent + 4, ' ') << "return JS::Any();\n";
    os << std::string(indent, ' ') << "}, " << params.size() << ", u\"" << (name.empty() ? "anonymous" : name) << "\"));\n";
    return os;
}

}