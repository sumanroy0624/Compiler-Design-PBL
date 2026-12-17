#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct Quad {
    std::string lhs;
    std::string arg1;
    std::string op;   // empty if copy/assign
    std::string arg2; // empty if copy/assign
    bool is_copy = false;
};

static std::string trim(const std::string& s) {
    size_t l = 0;
    while (l < s.size() && std::isspace(static_cast<unsigned char>(s[l]))) ++l;
    size_t r = s.size();
    while (r > l && std::isspace(static_cast<unsigned char>(s[r - 1]))) --r;
    return s.substr(l, r - l);
}

static bool is_number(const std::string& s) {
    if (s.empty()) return false;
    size_t i = (s[0] == '-' || s[0] == '+') ? 1 : 0;
    if (i == s.size()) return false;
    for (; i < s.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
    }
    return true;
}

static std::string to_str(const Quad& q) {
    if (q.is_copy) return q.lhs + " = " + q.arg1;
    return q.lhs + " = " + q.arg1 + " " + q.op + " " + q.arg2;
}

// Parses "x = y + z" or "x = y"
static bool parse_line(const std::string& raw, Quad& out) {
    std::string line = trim(raw);
    if (line.empty() || line[0] == '#') return false;

    auto eq = line.find('=');
    if (eq == std::string::npos) return false;

    out.lhs = trim(line.substr(0, eq));
    std::string rhs = trim(line.substr(eq + 1));
    if (out.lhs.empty() || rhs.empty()) return false;

    std::istringstream iss(rhs);
    std::string t1, op, t2, extra;
    if (!(iss >> t1)) return false;

    if (!(iss >> op)) {
        out.is_copy = true;
        out.arg1 = t1;
        out.op.clear();
        out.arg2.clear();
        return true;
    }

    if (!(iss >> t2) || (iss >> extra)) return false;
    out.is_copy = false;
    out.arg1 = t1;
    out.op = op;
    out.arg2 = t2;
    return true;
}

class CodeOptimizer {
public:
    CodeOptimizer(const std::vector<std::string>& lines, std::unordered_set<std::string> live_out)
        : live_out_(std::move(live_out)) {
        for (const auto& l : lines) {
            Quad q;
            if (parse_line(l, q)) {
                ir_.push_back(q);
                raw_input_.push_back(trim(l));
            }
        }
    }

    int run(int max_passes = 10) {
        int pass = 0;
        while (pass < max_passes) {
            ++pass;
            bool changed = false;
            changed = prop_constants() || changed;
            changed = fold_constants() || changed;
            changed = simplify_algebra() || changed;
            changed = prop_copies() || changed;
            changed = eliminate_cse() || changed;
            changed = eliminate_dead_code() || changed;
            if (!changed) break;
        }
        return pass;
    }

    void show_summary(int passes_taken) const {
        std::cout << "Input (" << raw_input_.size() << " lines):\n";
        for (size_t i = 0; i < raw_input_.size(); ++i) {
            std::cout << "  " << i + 1 << ". " << raw_input_[i] << "\n";
        }

        std::cout << "\nChanges made:\n";
        if (notes_.empty()) {
            std::cout << "  (none)\n";
        } else {
            for (const auto& n : notes_) std::cout << "  - " << n << "\n";
        }

        std::cout << "\nOptimized (" << ir_.size() << " lines, " << passes_taken << " pass(es)):\n";
        for (size_t i = 0; i < ir_.size(); ++i) {
            std::cout << "  " << i + 1 << ". " << to_str(ir_[i]) << "\n";
        }

        if (!raw_input_.empty()) {
            double saved = 100.0 * (raw_input_.size() - ir_.size()) / raw_input_.size();
            std::cout << "\nLine reduction: " << saved << "%\n";
        }
    }

private:
    std::vector<std::string> raw_input_;
    std::vector<Quad> ir_;
    std::unordered_set<std::string> live_out_;
    mutable std::vector<std::string> notes_;

    void record(const std::string& tag, const std::string& before, const std::string& after) {
        notes_.push_back("[" + tag + "] " + before + " => " + after);
    }

    bool prop_constants() {
        bool changed = false;
        std::unordered_map<std::string, std::string> known;

        for (auto& q : ir_) {
            std::string before = to_str(q);
            if (q.is_copy) {
                auto it = known.find(q.arg1);
                if (it != known.end()) {
                    q.arg1 = it->second;
                    changed = true;
                    record("const-prop", before, to_str(q));
                }
                if (is_number(q.arg1)) {
                    known[q.lhs] = q.arg1;
                } else {
                    known.erase(q.lhs);
                }
            } else {
                auto it1 = known.find(q.arg1);
                if (it1 != known.end()) {
                    q.arg1 = it1->second;
                    changed = true;
                }
                auto it2 = known.find(q.arg2);
                if (it2 != known.end()) {
                    q.arg2 = it2->second;
                    changed = true;
                }
                if (to_str(q) != before) {
                    record("const-prop", before, to_str(q));
                }
                known.erase(q.lhs);
            }
        }
        return changed;
    }

    bool fold_constants() {
        bool changed = false;
        for (auto& q : ir_) {
            if (q.is_copy) continue;
            if (!is_number(q.arg1) || !is_number(q.arg2)) continue;

            int a = std::stoi(q.arg1);
            int b = std::stoi(q.arg2);
            int val = 0;

            if (q.op == "+") val = a + b;
            else if (q.op == "-") val = a - b;
            else if (q.op == "*") val = a * b;
            else if (q.op == "/" && b != 0) val = a / b;
            else continue;

            std::string before = to_str(q);
            q.is_copy = true;
            q.arg1 = std::to_string(val);
            q.op.clear();
            q.arg2.clear();
            changed = true;
            record("const-fold", before, to_str(q));
        }
        return changed;
    }

    bool simplify_algebra() {
        bool changed = false;
        for (auto& q : ir_) {
            if (q.is_copy) continue;
            std::string before = to_str(q);

            if (q.op == "+") {
                if (q.arg2 == "0") {
                    q.is_copy = true; q.op.clear(); q.arg2.clear();
                } else if (q.arg1 == "0") {
                    q.is_copy = true; q.arg1 = q.arg2; q.op.clear(); q.arg2.clear();
                }
            } else if (q.op == "-") {
                if (q.arg2 == "0") {
                    q.is_copy = true; q.op.clear(); q.arg2.clear();
                } else if (q.arg1 == q.arg2) {
                    q.is_copy = true; q.arg1 = "0"; q.op.clear(); q.arg2.clear();
                }
            } else if (q.op == "*") {
                if (q.arg1 == "0" || q.arg2 == "0") {
                    q.is_copy = true; q.arg1 = "0"; q.op.clear(); q.arg2.clear();
                } else if (q.arg2 == "1") {
                    q.is_copy = true; q.op.clear(); q.arg2.clear();
                } else if (q.arg1 == "1") {
                    q.is_copy = true; q.arg1 = q.arg2; q.op.clear(); q.arg2.clear();
                } else if (q.arg2 == "2") {
                    q.arg2 = q.arg1; q.op = "+";
                } else if (q.arg1 == "2") {
                    q.arg1 = q.arg2; q.op = "+";
                }
            } else if (q.op == "/") {
                if (q.arg2 == "1") {
                    q.is_copy = true; q.op.clear(); q.arg2.clear();
                } else if (q.arg1 == q.arg2 && q.arg1 != "0") {
                    q.is_copy = true; q.arg1 = "1"; q.op.clear(); q.arg2.clear();
                }
            }

            if (to_str(q) != before) {
                changed = true;
                record("simplify", before, to_str(q));
            }
        }
        return changed;
    }

    bool prop_copies() {
        bool changed = false;
        std::unordered_map<std::string, std::string> alias;

        auto drop_var = [&](const std::string& v) {
            for (auto it = alias.begin(); it != alias.end();) {
                if (it->first == v || it->second == v) it = alias.erase(it);
                else ++it;
            }
        };

        for (auto& q : ir_) {
            std::string before = to_str(q);
            if (q.is_copy) {
                auto it = alias.find(q.arg1);
                if (it != alias.end()) {
                    q.arg1 = it->second;
                    changed = true;
                }
                if (to_str(q) != before) record("copy-prop", before, to_str(q));
                drop_var(q.lhs);
                if (!is_number(q.arg1) && q.lhs != q.arg1) {
                    alias[q.lhs] = q.arg1;
                }
            } else {
                auto it1 = alias.find(q.arg1);
                if (it1 != alias.end()) { q.arg1 = it1->second; changed = true; }
                auto it2 = alias.find(q.arg2);
                if (it2 != alias.end()) { q.arg2 = it2->second; changed = true; }
                if (to_str(q) != before) record("copy-prop", before, to_str(q));
                drop_var(q.lhs);
            }
        }
        return changed;
    }

    bool eliminate_cse() {
        bool changed = false;
        // key: "op#a#b" -> variable holding result
        std::unordered_map<std::string, std::string> seen;

        auto kill_using = [&](const std::string& v) {
            for (auto it = seen.begin(); it != seen.end();) {
                const std::string& k = it->first;
                size_t p1 = k.find('#');
                size_t p2 = k.find('#', p1 + 1);
                std::string a = k.substr(p1 + 1, p2 - p1 - 1);
                std::string b = k.substr(p2 + 1);
                if (it->second == v || a == v || b == v) it = seen.erase(it);
                else ++it;
            }
        };

        for (auto& q : ir_) {
            if (q.is_copy) {
                kill_using(q.lhs);
                continue;
            }

            std::string a = q.arg1, b = q.arg2;
            if ((q.op == "+" || q.op == "*") && a > b) std::swap(a, b);
            std::string key = q.op + "#" + a + "#" + b;

            auto hit = seen.find(key);
            if (hit != seen.end() && hit->second != q.lhs) {
                std::string before = to_str(q);
                q.is_copy = true;
                q.arg1 = hit->second;
                q.op.clear();
                q.arg2.clear();
                changed = true;
                record("cse", before, to_str(q));
            } else {
                kill_using(q.lhs);
                seen[key] = q.lhs;
            }
        }
        return changed;
    }

    bool eliminate_dead_code() {
        bool changed = false;
        std::unordered_set<std::string> live = live_out_;
        std::vector<Quad> kept;
        kept.reserve(ir_.size());

        for (int i = static_cast<int>(ir_.size()) - 1; i >= 0; --i) {
            const Quad& q = ir_[i];
            if (live.find(q.lhs) == live.end()) {
                changed = true;
                record("dce", to_str(q), "(removed)");
                continue;
            }
            live.erase(q.lhs);
            if (!is_number(q.arg1)) live.insert(q.arg1);
            if (!q.is_copy && !is_number(q.arg2)) live.insert(q.arg2);
            kept.push_back(q);
        }

        std::reverse(kept.begin(), kept.end());
        ir_ = std::move(kept);
        return changed;
    }
};

int main() {
    std::vector<std::string> prog = {
        "a = 2 + 3",
        "b = a * 4",
        "c = x + 0",
        "t1 = y * 2",
        "t2 = y * 2",
        "t3 = t1",
        "unused = 99 + 1",
        "result = b + c",
        "final = result + t2",
        "out = final + t3"
    };

    CodeOptimizer opt(prog, {"out"});
    int passes = opt.run();
    opt.show_summary(passes);
    return 0;
}
