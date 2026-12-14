#pragma once

// 测试期手写 Token 的辅助构造器（A 的扫描器完成前的过渡，接口不变）。
//
// 用法：链式添加 Token，行列号自动按词素宽度推进，与 A 的扫描规则一致
// （kind=关键字的原文 / "IDENT" / "NUMBER" / 符号原文，列指向词素首字符）。
//   minic::testing::TokenBuilder b;
//   b.kw("int").id("x").sym("=").num("10").sym(";");
//   auto tokens = b.build();     // build() 追加末位 EOF
//   b.take();                    // 只取当前 Token，不追加 EOF（违约输入用例）

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "minic/lexer/token.hpp"

namespace minic::testing {

class TokenBuilder {
public:
    // 关键字：kind 直接使用原文（int if else while read write）。
    TokenBuilder& kw(std::string_view lexeme) {
        return push(std::string(lexeme), std::string(lexeme));
    }
    // 标识符：kind 固定为 IDENT。
    TokenBuilder& id(std::string_view name) {
        return push("IDENT", std::string(name));
    }
    // 整数：kind 固定为 NUMBER，词素原文保留前导零。
    TokenBuilder& num(std::string_view lexeme) {
        return push("NUMBER", std::string(lexeme));
    }
    // 符号与运算符：kind = 原文。
    TokenBuilder& sym(std::string_view text) {
        return push(std::string(text), std::string(text));
    }
    // 换行：行号加一，列号回到 1（等价于源码中的一个换行符）。
    TokenBuilder& newline() {
        ++line_;
        column_ = 1;
        return *this;
    }
    // 显式指定下一个 Token 的位置（默认按词素宽度自动推进，不模拟空格）。
    // 需要断言行列的用例（如报错定位）用它编码真实源文本布局。
    TokenBuilder& at(std::size_t line, std::size_t column) {
        next_line_ = line;
        next_column_ = column;
        return *this;
    }

    // 返回当前 Token 序列（不含 EOF），用于构造违约输入。
    std::vector<Token> take() const {
        return tokens_;
    }
    // 追加末位 EOF（位置为当前光标）并返回完整序列。
    std::vector<Token> build() {
        tokens_.push_back(Token{"EOF", "", line_, column_});
        return std::move(tokens_);
    }

private:
    TokenBuilder& push(std::string kind, std::string lexeme) {
        const std::size_t width = lexeme.size();
        if (next_line_ != 0) {
            line_ = next_line_;
            column_ = next_column_;
            next_line_ = 0;
        }
        tokens_.push_back(Token{std::move(kind), std::move(lexeme), line_, column_});
        column_ += width;
        return *this;
    }

    std::vector<Token> tokens_;
    std::size_t line_ = 1;
    std::size_t column_ = 1;
    std::size_t next_line_ = 0;   // 非 0 表示下一个 Token 使用显式位置
    std::size_t next_column_ = 0;
};

}  // namespace minic::testing
