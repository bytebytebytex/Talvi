// Встроенный помощник: отвечает на простые команды, всё локально.
#include "app.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <random>

namespace {
std::mt19937 &rng() {
    static std::mt19937 g{std::random_device{}()};
    return g;
}
int roll(int n) { return (int)(rng()() % (unsigned)n); }

// Калькулятор: + - * / скобки, дробные числа.
struct Calc {
    const char *p;
    bool ok = true;
    int depth = 0;
    void ws() { while (*p == ' ') p++; }
    double sum() {
        double v = product();
        for (ws(); *p == '+' || *p == '-'; ws()) { char op = *p++; double r = product(); v = op == '+' ? v + r : v - r; }
        return v;
    }
    double product() {
        double v = unit();
        for (ws(); *p == '*' || *p == '/'; ws()) { char op = *p++; double r = unit(); v = op == '*' ? v * r : v / r; }
        return v;
    }
    double unit() {
        ws();
        if (++depth > 200) { ok = false; return 0; }
        double v = 0;
        if (*p == '-') { p++; v = -unit(); }
        else if (*p == '(') { p++; v = sum(); ws(); if (*p == ')') p++; else ok = false; }
        else {
            bool digits = false, frac = false;
            double scale = 1;
            for (; (*p >= '0' && *p <= '9') || ((*p == '.' || *p == ',') && !frac); p++) {
                if (*p == '.' || *p == ',') { frac = true; continue; }
                digits = true;
                if (frac) { scale /= 10; v += (*p - '0') * scale; } else v = v * 10 + (*p - '0');
            }
            if (!digits) ok = false;
        }
        depth--;
        return v;
    }
};

bool starts(const std::string &s, const char *prefix) { return s.rfind(prefix, 0) == 0; }
}

std::string botReply(const std::string &message, std::string &themeRequest) {
    std::string m = utf8Lower(message);
    while (!m.empty() && (m.back() == ' ' || m.back() == '!' || m.back() == '?' || m.back() == '.' || m.back() == '\n')) m.pop_back();
    if (!m.empty() && m[0] == '/') m.erase(0, 1);
    char buf[128];
    std::time_t now = std::time(nullptr);
    std::tm *t = std::localtime(&now);

    if (m == "помощь" || m == "help" || m == "start")
        return "Вот что я умею:\n• время, дата\n• монетка, кубик\n• шутка\n• посчитай 2+2*2\n• тема полночь (или другая)\n• секреты";
    if (starts(m, "привет") || starts(m, "здравствуй") || starts(m, "хай")) return "Привет! Как дела? Напиши «помощь», если нужна подсказка.";
    if (m == "время") { std::strftime(buf, sizeof buf, "Сейчас %H:%M.", t); return buf; }
    if (m == "дата") { std::strftime(buf, sizeof buf, "Сегодня %d.%m.%Y.", t); return buf; }
    if (m == "монетка") return roll(2) ? "Орёл!" : "Решка!";
    if (m == "кубик") { std::snprintf(buf, sizeof buf, "Выпало %d.", roll(6) + 1); return buf; }
    if (m == "шутка") {
        static const char *jokes[] = {
            "Программист ставит на тумбочку два стакана: полный — если захочет пить, пустой — если не захочет.",
            "— Почему код не работает? — Не знаю. — А почему теперь работает? — Тоже не знаю.",
            "Барсук спросил крота, как у того с планами на будущее. Крот ответил: «Пока не вижу».",
            "Лучшее место для секретов — файл с названием «Новая папка (7)»."};
        return jokes[roll(4)];
    }
    if (starts(m, "посчитай")) {
        std::string expr = m.substr(std::string("посчитай").size());
        Calc c{expr.c_str()};
        double v = c.sum();
        c.ws();
        if (!c.ok || *c.p || !std::isfinite(v)) return "Не получилось посчитать. Пример: посчитай (2+3)*4";
        std::snprintf(buf, sizeof buf, "Получается %.10g", v);
        return buf;
    }
    if (starts(m, "тема")) {
        std::string want = m.size() > std::string("тема ").size() ? m.substr(std::string("тема ").size()) : "";
        for (const auto &th : themes())
            if (!want.empty() && utf8Lower(th.name) == want) { themeRequest = th.id; return std::string("Готово, включаю тему «") + th.name + "»."; }
        return "Темы: Снег, Графит, Полночь, Лес, Персик, Лаванда, Кофе, Чёрная.";
    }
    if (m == "секреты" || m == "секрет")
        return "Тсс…\n• Ctrl+K — командная строка\n• Ctrl+L — быстрый замок\n• Ctrl+B — режим от посторонних глаз\n• двойной клик по сообщению — сердечко\n• в окне «О программе» постучи по версии семь раз\n• старый код: ↑ ↑ ↓ ↓ ← → ← → B A";
    if (starts(m, "спасибо")) return "Всегда пожалуйста!";
    if (m == "пока") return "Пока! Я буду тут.";
    return "Я пока простой помощник и такого не знаю. Напиши «помощь».";
}
