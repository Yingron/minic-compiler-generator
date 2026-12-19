#pragma once

#include "minic/parser/ast.hpp"

#include <string>

namespace minic {

// 每次调用独立编号。表达式比较结果为 0 或 1，ifz 在操作数为 0 时跳转。
// 无初始化的声明不生成赋值，空程序返回空字符串。
std::string emit_tac(const Ast& ast);

}  // namespace minic
