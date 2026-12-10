/* cpp_algo: graph, matrix and dynamic-programming algorithms for Iskra.
 *
 * Build (from the project root):
 *   g++ -std=c++17 -O2 -shared -static-libgcc -static-libstdc++ ^
 *       -Isrc plugins\cpp_algo.cpp -o plugins\cpp_algo.dll
 *
 * Use:
 *   load_plugin("plugins/cpp_algo.dll")
 *   print(algo.dijkstra(4, [[0,1,1],[1,2,2],[0,2,4]], 0))
 *   print(algo.lcs("iskra", "spark"))
 *
 * Every function is also exported under the flat algo_* name.
 */

#include "iskra_plugin.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <queue>
#include <string>
#include <utility>
#include <vector>

static iskra::Plugin* P;

static Value int_list(VM* vm, const std::vector<int64_t>& values) {
    std::vector<Value> items;
    items.reserve(values.size());
    for (int64_t value : values) items.push_back(P->integer(value));
    (void)vm;
    return P->list(items);
}

static Value number_list(VM* vm, const std::vector<double>& values) {
    std::vector<Value> items;
    items.reserve(values.size());
    for (double value : values) items.push_back(P->number(value));
    (void)vm;
    return P->list(items);
}

static Value nested_lists(VM* vm, const std::vector<std::vector<Value>>& groups) {
    ObjList* outer = P->api()->list_new(vm);
    Value outer_value = iskra::detail::make_obj(outer);
    P->api()->push(vm, outer_value);
    for (const std::vector<Value>& group : groups) {
        ObjList* inner = P->api()->list_new(vm);
        Value inner_value = iskra::detail::make_obj(inner);
        P->api()->push(vm, inner_value);
        for (Value item : group) P->api()->list_push(vm, inner, item);
        P->api()->pop(vm);
        P->api()->push(vm, inner_value);
        P->api()->list_push(vm, outer, inner_value);
        P->api()->pop(vm);
    }
    P->api()->pop(vm);
    return outer_value;
}

static bool read_int(Value value, int64_t* out) {
    if (value.type == VAL_INT) { *out = value.as.integer; return true; }
    if (value.type == VAL_FLOAT) { *out = (int64_t)value.as.floating; return true; }
    return false;
}

static bool read_number(Value value, double* out) {
    if (value.type == VAL_INT) { *out = (double)value.as.integer; return true; }
    if (value.type == VAL_FLOAT) { *out = value.as.floating; return true; }
    return false;
}

static bool int_items(ObjList* list, std::vector<int64_t>* out, const char* name) {
    out->clear();
    out->reserve((size_t)list->count);
    for (int i = 0; i < list->count; i++) {
        int64_t value;
        if (!read_int(list->items[i], &value))
            return P->error("%s() expects a list of integers", name);
        out->push_back(value);
    }
    return true;
}

static bool number_items(ObjList* list, std::vector<double>* out, const char* name) {
    out->clear();
    out->reserve((size_t)list->count);
    for (int i = 0; i < list->count; i++) {
        double value;
        if (!read_number(list->items[i], &value))
            return P->error("%s() expects a list of numbers", name);
        out->push_back(value);
    }
    return true;
}

static bool matrix_items(ObjList* list, std::vector<std::vector<double>>* out,
                         const char* name, int* columns) {
    out->clear();
    *columns = -1;
    for (int i = 0; i < list->count; i++) {
        Value row = list->items[i];
        if (row.type != VAL_OBJ || row.as.obj->type != OBJ_LIST)
            return P->error("%s() expects a list of rows", name);
        ObjList* row_list = (ObjList*)row.as.obj;
        if (*columns < 0) *columns = row_list->count;
        else if (*columns != row_list->count)
            return P->error("%s() rows must have the same length", name);
        std::vector<double> values;
        if (!number_items(row_list, &values, name)) return false;
        out->push_back(std::move(values));
    }
    if (*columns < 0) *columns = 0;
    return true;
}

static Value matrix_value(VM* vm, const std::vector<std::vector<double>>& matrix) {
    std::vector<std::vector<Value>> groups;
    groups.reserve(matrix.size());
    for (const std::vector<double>& row : matrix) {
        std::vector<Value> values;
        values.reserve(row.size());
        for (double value : row) values.push_back(P->number(value));
        groups.push_back(std::move(values));
    }
    return nested_lists(vm, groups);
}

/* --------------------------------------------------------------- ordering */

static bool f_binary_search(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, "algo.binary_search", &list)) return false;
    int64_t target;
    if (!P->get_int(argc, args, 1, "algo.binary_search", &target)) return false;
    int lo = 0, hi = list->count - 1, found = -1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        int64_t value;
        if (!read_int(list->items[mid], &value)) return P->error("algo.binary_search() expects numbers");
        if (value == target) { found = mid; break; }
        if (value < target) lo = mid + 1;
        else hi = mid - 1;
    }
    *out = P->integer(found);
    (void)vm;
    return true;
}

static bool bound_search(VM* vm, int argc, Value* args, Value* out,
                         const char* name, bool upper) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, name, &list)) return false;
    int64_t target;
    if (!P->get_int(argc, args, 1, name, &target)) return false;
    int lo = 0, hi = list->count;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        int64_t value;
        if (!read_int(list->items[mid], &value)) return P->error("%s() expects numbers", name);
        if (value < target || (upper && value == target)) lo = mid + 1;
        else hi = mid;
    }
    *out = P->integer(lo);
    (void)vm;
    return true;
}

static bool f_lower_bound(VM* vm, int argc, Value* args, Value* out) {
    return bound_search(vm, argc, args, out, "algo.lower_bound", false);
}

static bool f_upper_bound(VM* vm, int argc, Value* args, Value* out) {
    return bound_search(vm, argc, args, out, "algo.upper_bound", true);
}

static bool f_is_sorted(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, "algo.is_sorted", &list)) return false;
    bool sorted = true;
    for (int i = 1; i < list->count && sorted; i++) {
        double a, b;
        if (!read_number(list->items[i - 1], &a) || !read_number(list->items[i], &b))
            return P->error("algo.is_sorted() expects numbers");
        if (a > b) sorted = false;
    }
    *out = P->boolean(sorted);
    (void)vm;
    return true;
}

/* ------------------------------------------------------- dynamic programming */

static bool lcs_impl(std::string a, std::string b, std::string* result) {
    int n = (int)a.size(), m = (int)b.size();
    std::vector<std::vector<int>> dp((size_t)n + 1, std::vector<int>((size_t)m + 1, 0));
    for (int i = 1; i <= n; i++)
        for (int j = 1; j <= m; j++)
            dp[(size_t)i][(size_t)j] = a[i - 1] == b[j - 1]
                ? dp[(size_t)i - 1][(size_t)j - 1] + 1
                : std::max(dp[(size_t)i - 1][(size_t)j], dp[(size_t)i][(size_t)j - 1]);
    result->clear();
    int i = n, j = m;
    while (i > 0 && j > 0) {
        if (a[i - 1] == b[j - 1]) { result->push_back(a[i - 1]); i--; j--; }
        else if (dp[(size_t)i - 1][(size_t)j] >= dp[(size_t)i][(size_t)j - 1]) i--;
        else j--;
    }
    std::reverse(result->begin(), result->end());
    return true;
}

static bool f_lcs(VM* vm, int argc, Value* args, Value* out) {
    std::string a, b;
    if (!P->get_string(argc, args, 0, "algo.lcs", &a)) return false;
    if (!P->get_string(argc, args, 1, "algo.lcs", &b)) return false;
    std::string result;
    if (!lcs_impl(a, b, &result)) return false;
    *out = P->string(result);
    (void)vm;
    return true;
}

static bool f_lcs_length(VM* vm, int argc, Value* args, Value* out) {
    std::string a, b, result;
    if (!P->get_string(argc, args, 0, "algo.lcs_length", &a)) return false;
    if (!P->get_string(argc, args, 1, "algo.lcs_length", &b)) return false;
    lcs_impl(a, b, &result);
    *out = P->integer((int64_t)result.size());
    (void)vm;
    return true;
}

static bool f_knapsack(VM* vm, int argc, Value* args, Value* out) {
    ObjList* weights_list = NULL;
    ObjList* values_list = NULL;
    int64_t capacity;
    if (!P->get_list(argc, args, 0, "algo.knapsack", &weights_list)) return false;
    if (!P->get_list(argc, args, 1, "algo.knapsack", &values_list)) return false;
    if (!P->get_int(argc, args, 2, "algo.knapsack", &capacity)) return false;
    if (weights_list->count != values_list->count)
        return P->error("algo.knapsack() lists must have the same length");
    if (capacity < 0) return P->error("algo.knapsack() capacity must be non-negative");
    std::vector<int64_t> weights, values;
    if (!int_items(weights_list, &weights, "algo.knapsack")) return false;
    if (!int_items(values_list, &values, "algo.knapsack")) return false;
    std::vector<int64_t> dp((size_t)capacity + 1, 0);
    for (size_t i = 0; i < weights.size(); i++) {
        if (weights[i] < 0) return P->error("algo.knapsack() weights must be non-negative");
        for (int64_t w = capacity; w >= weights[i]; w--)
            dp[(size_t)w] = std::max(dp[(size_t)w], dp[(size_t)(w - weights[i])] + values[i]);
    }
    *out = P->integer(dp[(size_t)capacity]);
    (void)vm;
    return true;
}

static bool f_coin_change(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    int64_t amount;
    if (!P->get_list(argc, args, 0, "algo.coin_change", &list)) return false;
    if (!P->get_int(argc, args, 1, "algo.coin_change", &amount)) return false;
    if (amount < 0) { *out = P->integer(-1); return true; }
    std::vector<int64_t> coins;
    if (!int_items(list, &coins, "algo.coin_change")) return false;
    const int64_t inf = amount + 1;
    std::vector<int64_t> dp((size_t)amount + 1, inf);
    dp[0] = 0;
    for (int64_t a = 1; a <= amount; a++)
        for (int64_t coin : coins)
            if (coin > 0 && coin <= a && dp[(size_t)(a - coin)] + 1 < dp[(size_t)a])
                dp[(size_t)a] = dp[(size_t)(a - coin)] + 1;
    *out = P->integer(dp[(size_t)amount] >= inf ? -1 : dp[(size_t)amount]);
    (void)vm;
    return true;
}

static bool f_lis(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, "algo.lis", &list)) return false;
    std::vector<int64_t> values;
    if (!int_items(list, &values, "algo.lis")) return false;
    std::vector<int64_t> tails;
    for (int64_t value : values) {
        auto it = std::lower_bound(tails.begin(), tails.end(), value);
        if (it == tails.end()) tails.push_back(value);
        else *it = value;
    }
    *out = P->integer((int64_t)tails.size());
    (void)vm;
    return true;
}

static bool f_lis_sequence(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, "algo.lis_sequence", &list)) return false;
    std::vector<int64_t> values;
    if (!int_items(list, &values, "algo.lis_sequence")) return false;
    int n = (int)values.size();
    std::vector<int> length((size_t)n, 1), parent((size_t)n, -1);
    int best = -1;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < i; j++) {
            if (values[j] < values[i] && length[j] + 1 > length[i]) {
                length[i] = length[j] + 1;
                parent[i] = j;
            }
        }
        if (best < 0 || length[i] > length[best]) best = i;
    }
    std::vector<int64_t> sequence;
    for (int at = best; at >= 0; at = parent[at]) sequence.push_back(values[at]);
    std::reverse(sequence.begin(), sequence.end());
    *out = int_list(vm, sequence);
    return true;
}

/* ---------------------------------------------------------------- graphs */

static bool read_edges(ObjList* list, std::vector<std::pair<int,int>>* edges,
                       bool weighted, std::vector<double>* weights, const char* name) {
    edges->clear();
    weights->clear();
    for (int i = 0; i < list->count; i++) {
        Value item = list->items[i];
        if (item.type != VAL_OBJ || item.as.obj->type != OBJ_LIST)
            return P->error("%s() expects edges as [u, v] or [u, v, w]", name);
        ObjList* edge = (ObjList*)item.as.obj;
        int64_t u, v;
        if (edge->count < 2 || !read_int(edge->items[0], &u) || !read_int(edge->items[1], &v))
            return P->error("%s() edges must start with two integers", name);
        edges->push_back({ (int)u, (int)v });
        if (weighted) {
            double w = 1;
            if (edge->count >= 3 && !read_number(edge->items[2], &w))
                return P->error("%s() edge weights must be numbers", name);
            weights->push_back(w);
        }
    }
    return true;
}

static bool check_nodes(int64_t nodes, const std::vector<std::pair<int,int>>& edges,
                        const char* name) {
    if (nodes < 0) return P->error("%s() node count must be non-negative", name);
    for (auto& edge : edges) {
        if (edge.first < 0 || edge.first >= nodes || edge.second < 0 || edge.second >= nodes)
            return P->error("%s() edge refers to a missing node", name);
    }
    return true;
}

static bool f_bfs(VM* vm, int argc, Value* args, Value* out) {
    int64_t nodes;
    ObjList* edge_list = NULL;
    int64_t start;
    if (!P->get_int(argc, args, 0, "algo.bfs", &nodes)) return false;
    if (!P->get_list(argc, args, 1, "algo.bfs", &edge_list)) return false;
    if (!P->get_int(argc, args, 2, "algo.bfs", &start)) return false;
    std::vector<std::pair<int,int>> edges;
    std::vector<double> weights;
    if (!read_edges(edge_list, &edges, false, &weights, "algo.bfs")) return false;
    if (!check_nodes(nodes, edges, "algo.bfs")) return false;
    if (start < 0 || start >= nodes) return P->error("algo.bfs() start is out of range");
    std::vector<std::vector<int>> graph((size_t)nodes);
    for (auto& edge : edges) {
        graph[(size_t)edge.first].push_back(edge.second);
        graph[(size_t)edge.second].push_back(edge.first);
    }
    std::vector<int64_t> distance((size_t)nodes, -1);
    std::vector<int> queue;
    queue.push_back((int)start);
    distance[(size_t)start] = 0;
    for (size_t head = 0; head < queue.size(); head++) {
        int node = queue[head];
        for (int next : graph[(size_t)node]) {
            if (distance[(size_t)next] < 0) {
                distance[(size_t)next] = distance[(size_t)node] + 1;
                queue.push_back(next);
            }
        }
    }
    *out = int_list(vm, distance);
    return true;
}

static bool f_dfs(VM* vm, int argc, Value* args, Value* out) {
    int64_t nodes;
    ObjList* edge_list = NULL;
    int64_t start;
    if (!P->get_int(argc, args, 0, "algo.dfs", &nodes)) return false;
    if (!P->get_list(argc, args, 1, "algo.dfs", &edge_list)) return false;
    if (!P->get_int(argc, args, 2, "algo.dfs", &start)) return false;
    std::vector<std::pair<int,int>> edges;
    std::vector<double> weights;
    if (!read_edges(edge_list, &edges, false, &weights, "algo.dfs")) return false;
    if (!check_nodes(nodes, edges, "algo.dfs")) return false;
    if (start < 0 || start >= nodes) return P->error("algo.dfs() start is out of range");
    std::vector<std::vector<int>> graph((size_t)nodes);
    for (auto& edge : edges) {
        graph[(size_t)edge.first].push_back(edge.second);
        graph[(size_t)edge.second].push_back(edge.first);
    }
    std::vector<char> seen((size_t)nodes, 0);
    std::vector<int> order;
    std::vector<int> stack{ (int)start };
    while (!stack.empty()) {
        int node = stack.back();
        stack.pop_back();
        if (seen[(size_t)node]) continue;
        seen[(size_t)node] = 1;
        order.push_back(node);
        for (auto it = graph[(size_t)node].rbegin(); it != graph[(size_t)node].rend(); ++it)
            if (!seen[(size_t)*it]) stack.push_back(*it);
    }
    *out = int_list(vm, std::vector<int64_t>(order.begin(), order.end()));
    return true;
}

static bool f_topological_sort(VM* vm, int argc, Value* args, Value* out) {
    int64_t nodes;
    ObjList* edge_list = NULL;
    if (!P->get_int(argc, args, 0, "algo.topological_sort", &nodes)) return false;
    if (!P->get_list(argc, args, 1, "algo.topological_sort", &edge_list)) return false;
    std::vector<std::pair<int,int>> edges;
    std::vector<double> weights;
    if (!read_edges(edge_list, &edges, false, &weights, "algo.topological_sort")) return false;
    if (!check_nodes(nodes, edges, "algo.topological_sort")) return false;
    std::vector<std::vector<int>> graph((size_t)nodes);
    std::vector<int> incoming((size_t)nodes, 0);
    for (auto& edge : edges) {
        graph[(size_t)edge.first].push_back(edge.second);
        incoming[(size_t)edge.second]++;
    }
    std::vector<int> queue;
    for (int i = 0; i < nodes; i++) if (incoming[(size_t)i] == 0) queue.push_back(i);
    std::vector<int64_t> order;
    for (size_t head = 0; head < queue.size(); head++) {
        int node = queue[head];
        order.push_back(node);
        for (int next : graph[(size_t)node])
            if (--incoming[(size_t)next] == 0) queue.push_back(next);
    }
    if ((int)order.size() != nodes) return P->error("algo.topological_sort() found a cycle");
    *out = int_list(vm, order);
    return true;
}

static bool f_dijkstra(VM* vm, int argc, Value* args, Value* out) {
    int64_t nodes;
    ObjList* edge_list = NULL;
    int64_t start;
    if (!P->get_int(argc, args, 0, "algo.dijkstra", &nodes)) return false;
    if (!P->get_list(argc, args, 1, "algo.dijkstra", &edge_list)) return false;
    if (!P->get_int(argc, args, 2, "algo.dijkstra", &start)) return false;
    std::vector<std::pair<int,int>> edges;
    std::vector<double> weights;
    if (!read_edges(edge_list, &edges, true, &weights, "algo.dijkstra")) return false;
    if (!check_nodes(nodes, edges, "algo.dijkstra")) return false;
    if (start < 0 || start >= nodes) return P->error("algo.dijkstra() start is out of range");
    std::vector<std::vector<std::pair<int,double>>> graph((size_t)nodes);
    for (size_t i = 0; i < edges.size(); i++) {
        if (weights[i] < 0) return P->error("algo.dijkstra() weights must be non-negative");
        graph[(size_t)edges[i].first].push_back({ edges[i].second, weights[i] });
        graph[(size_t)edges[i].second].push_back({ edges[i].first, weights[i] });
    }
    const double inf = std::numeric_limits<double>::infinity();
    std::vector<double> distance((size_t)nodes, inf);
    typedef std::pair<double,int> Item;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> queue;
    distance[(size_t)start] = 0;
    queue.push({ 0, (int)start });
    while (!queue.empty()) {
        Item item = queue.top();
        queue.pop();
        int node = item.second;
        if (item.first > distance[(size_t)node]) continue;
        for (auto& next : graph[(size_t)node]) {
            double candidate = distance[(size_t)node] + next.second;
            if (candidate < distance[(size_t)next.first]) {
                distance[(size_t)next.first] = candidate;
                queue.push({ candidate, next.first });
            }
        }
    }
    std::vector<double> values;
    for (double value : distance) values.push_back(std::isinf(value) ? -1 : value);
    *out = number_list(vm, values);
    return true;
}

static bool f_floyd_warshall(VM* vm, int argc, Value* args, Value* out) {
    int64_t nodes;
    ObjList* edge_list = NULL;
    if (!P->get_int(argc, args, 0, "algo.floyd_warshall", &nodes)) return false;
    if (!P->get_list(argc, args, 1, "algo.floyd_warshall", &edge_list)) return false;
    std::vector<std::pair<int,int>> edges;
    std::vector<double> weights;
    if (!read_edges(edge_list, &edges, true, &weights, "algo.floyd_warshall")) return false;
    if (!check_nodes(nodes, edges, "algo.floyd_warshall")) return false;
    const double inf = std::numeric_limits<double>::infinity();
    std::vector<std::vector<double>> dist((size_t)nodes, std::vector<double>((size_t)nodes, inf));
    for (int i = 0; i < nodes; i++) dist[(size_t)i][(size_t)i] = 0;
    for (size_t i = 0; i < edges.size(); i++) {
        int u = edges[i].first, v = edges[i].second;
        if (weights[i] < dist[(size_t)u][(size_t)v]) dist[(size_t)u][(size_t)v] = weights[i];
    }
    for (int k = 0; k < nodes; k++)
        for (int i = 0; i < nodes; i++)
            for (int j = 0; j < nodes; j++)
                if (dist[(size_t)i][(size_t)k] + dist[(size_t)k][(size_t)j] < dist[(size_t)i][(size_t)j])
                    dist[(size_t)i][(size_t)j] = dist[(size_t)i][(size_t)k] + dist[(size_t)k][(size_t)j];
    for (auto& row : dist) for (double& value : row) if (std::isinf(value)) value = -1;
    *out = matrix_value(vm, dist);
    return true;
}

static bool f_is_bipartite(VM* vm, int argc, Value* args, Value* out) {
    int64_t nodes;
    ObjList* edge_list = NULL;
    if (!P->get_int(argc, args, 0, "algo.is_bipartite", &nodes)) return false;
    if (!P->get_list(argc, args, 1, "algo.is_bipartite", &edge_list)) return false;
    std::vector<std::pair<int,int>> edges;
    std::vector<double> weights;
    if (!read_edges(edge_list, &edges, false, &weights, "algo.is_bipartite")) return false;
    if (!check_nodes(nodes, edges, "algo.is_bipartite")) return false;
    std::vector<std::vector<int>> graph((size_t)nodes);
    for (auto& edge : edges) {
        graph[(size_t)edge.first].push_back(edge.second);
        graph[(size_t)edge.second].push_back(edge.first);
    }
    std::vector<int> color((size_t)nodes, -1);
    bool ok = true;
    for (int start = 0; start < nodes && ok; start++) {
        if (color[(size_t)start] >= 0) continue;
        std::vector<int> queue{ start };
        color[(size_t)start] = 0;
        for (size_t head = 0; head < queue.size() && ok; head++) {
            int node = queue[head];
            for (int next : graph[(size_t)node]) {
                if (color[(size_t)next] < 0) {
                    color[(size_t)next] = 1 - color[(size_t)node];
                    queue.push_back(next);
                } else if (color[(size_t)next] == color[(size_t)node]) { ok = false; break; }
            }
        }
    }
    *out = P->boolean(ok);
    (void)vm;
    return true;
}

static bool f_connected_components(VM* vm, int argc, Value* args, Value* out) {
    int64_t nodes;
    ObjList* edge_list = NULL;
    if (!P->get_int(argc, args, 0, "algo.connected_components", &nodes)) return false;
    if (!P->get_list(argc, args, 1, "algo.connected_components", &edge_list)) return false;
    std::vector<std::pair<int,int>> edges;
    std::vector<double> weights;
    if (!read_edges(edge_list, &edges, false, &weights, "algo.connected_components")) return false;
    if (!check_nodes(nodes, edges, "algo.connected_components")) return false;
    std::vector<std::vector<int>> graph((size_t)nodes);
    for (auto& edge : edges) {
        graph[(size_t)edge.first].push_back(edge.second);
        graph[(size_t)edge.second].push_back(edge.first);
    }
    std::vector<char> seen((size_t)nodes, 0);
    int components = 0;
    for (int start = 0; start < nodes; start++) {
        if (seen[(size_t)start]) continue;
        components++;
        std::vector<int> stack{ start };
        while (!stack.empty()) {
            int node = stack.back();
            stack.pop_back();
            if (seen[(size_t)node]) continue;
            seen[(size_t)node] = 1;
            for (int next : graph[(size_t)node]) if (!seen[(size_t)next]) stack.push_back(next);
        }
    }
    *out = P->integer(components);
    (void)vm;
    return true;
}

/* --------------------------------------------------------------- matrices */

static bool f_matrix_mul(VM* vm, int argc, Value* args, Value* out) {
    ObjList* a_list = NULL;
    ObjList* b_list = NULL;
    if (!P->get_list(argc, args, 0, "algo.matrix_mul", &a_list)) return false;
    if (!P->get_list(argc, args, 1, "algo.matrix_mul", &b_list)) return false;
    std::vector<std::vector<double>> a, b;
    int a_cols = 0, b_cols = 0;
    if (!matrix_items(a_list, &a, "algo.matrix_mul", &a_cols)) return false;
    if (!matrix_items(b_list, &b, "algo.matrix_mul", &b_cols)) return false;
    if (a_cols != (int)b.size())
        return P->error("algo.matrix_mul() shapes do not match");
    std::vector<std::vector<double>> result(a.size(), std::vector<double>((size_t)b_cols, 0));
    for (size_t i = 0; i < a.size(); i++)
        for (size_t k = 0; k < a[i].size(); k++)
            if (a[i][k] != 0)
                for (int j = 0; j < b_cols; j++)
                    result[i][(size_t)j] += a[i][k] * b[k][(size_t)j];
    *out = matrix_value(vm, result);
    return true;
}

static bool f_matrix_transpose(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, "algo.matrix_transpose", &list)) return false;
    std::vector<std::vector<double>> matrix;
    int cols = 0;
    if (!matrix_items(list, &matrix, "algo.matrix_transpose", &cols)) return false;
    std::vector<std::vector<double>> result((size_t)cols, std::vector<double>(matrix.size(), 0));
    for (size_t i = 0; i < matrix.size(); i++)
        for (int j = 0; j < cols; j++)
            result[(size_t)j][i] = matrix[i][(size_t)j];
    *out = matrix_value(vm, result);
    return true;
}

static bool f_matrix_identity(VM* vm, int argc, Value* args, Value* out) {
    int64_t n;
    if (!P->get_int(argc, args, 0, "algo.matrix_identity", &n)) return false;
    if (n < 0) return P->error("algo.matrix_identity() expects a non-negative size");
    std::vector<std::vector<double>> result((size_t)n, std::vector<double>((size_t)n, 0));
    for (int64_t i = 0; i < n; i++) result[(size_t)i][(size_t)i] = 1;
    *out = matrix_value(vm, result);
    return true;
}

static bool f_matrix_add(VM* vm, int argc, Value* args, Value* out) {
    ObjList* a_list = NULL;
    ObjList* b_list = NULL;
    if (!P->get_list(argc, args, 0, "algo.matrix_add", &a_list)) return false;
    if (!P->get_list(argc, args, 1, "algo.matrix_add", &b_list)) return false;
    std::vector<std::vector<double>> a, b;
    int a_cols = 0, b_cols = 0;
    if (!matrix_items(a_list, &a, "algo.matrix_add", &a_cols)) return false;
    if (!matrix_items(b_list, &b, "algo.matrix_add", &b_cols)) return false;
    if (a.size() != b.size() || a_cols != b_cols)
        return P->error("algo.matrix_add() shapes do not match");
    std::vector<std::vector<double>> result = a;
    for (size_t i = 0; i < a.size(); i++)
        for (int j = 0; j < a_cols; j++)
            result[i][(size_t)j] += b[i][(size_t)j];
    *out = matrix_value(vm, result);
    return true;
}

static bool f_dot(VM* vm, int argc, Value* args, Value* out) {
    ObjList* a_list = NULL;
    ObjList* b_list = NULL;
    if (!P->get_list(argc, args, 0, "algo.dot", &a_list)) return false;
    if (!P->get_list(argc, args, 1, "algo.dot", &b_list)) return false;
    std::vector<double> a, b;
    if (!number_items(a_list, &a, "algo.dot")) return false;
    if (!number_items(b_list, &b, "algo.dot")) return false;
    if (a.size() != b.size()) return P->error("algo.dot() vectors must have the same length");
    double total = 0;
    for (size_t i = 0; i < a.size(); i++) total += a[i] * b[i];
    *out = P->number(total);
    (void)vm;
    return true;
}

/* ------------------------------------------------------------- combinatorics */

static void hanoi_moves(int n, const std::string& from, const std::string& to,
                        const std::string& via, std::vector<std::string>* moves) {
    if (n <= 0) return;
    hanoi_moves(n - 1, from, via, to, moves);
    moves->push_back(from + "->" + to);
    hanoi_moves(n - 1, via, to, from, moves);
}

static bool f_hanoi(VM* vm, int argc, Value* args, Value* out) {
    int64_t n;
    std::string from, to, via;
    if (!P->get_int(argc, args, 0, "algo.hanoi", &n)) return false;
    if (!P->get_string(argc, args, 1, "algo.hanoi", &from)) return false;
    if (!P->get_string(argc, args, 2, "algo.hanoi", &to)) return false;
    if (!P->get_string(argc, args, 3, "algo.hanoi", &via)) return false;
    if (n < 1 || n > 20) return P->error("algo.hanoi() expects 1..20 disks");
    std::vector<std::string> moves;
    hanoi_moves((int)n, from, to, via, &moves);
    std::vector<Value> items;
    for (const std::string& move : moves) items.push_back(P->string(move));
    *out = P->list(items);
    (void)vm;
    return true;
}

static bool f_n_queens(VM* vm, int argc, Value* args, Value* out) {
    int64_t n;
    if (!P->get_int(argc, args, 0, "algo.n_queens", &n)) return false;
    if (n < 0 || n > 16) return P->error("algo.n_queens() expects 0..16");
    int size = (int)n;
    std::vector<char> columns((size_t)size, 0), diag1((size_t)size * 2 + 1, 0), diag2((size_t)size * 2 + 1, 0);
    int64_t count = 0;
    std::function<void(int)> place = [&](int row) {
        if (row == size) { count++; return; }
        for (int col = 0; col < size; col++) {
            int d1 = row + col, d2 = row - col + size;
            if (columns[(size_t)col] || diag1[(size_t)d1] || diag2[(size_t)d2]) continue;
            columns[(size_t)col] = diag1[(size_t)d1] = diag2[(size_t)d2] = 1;
            place(row + 1);
            columns[(size_t)col] = diag1[(size_t)d1] = diag2[(size_t)d2] = 0;
        }
    };
    place(0);
    *out = P->integer(count);
    (void)vm;
    return true;
}

static bool f_combinations(VM* vm, int argc, Value* args, Value* out) {
    int64_t n, k;
    if (!P->get_int(argc, args, 0, "algo.combinations", &n)) return false;
    if (!P->get_int(argc, args, 1, "algo.combinations", &k)) return false;
    if (n < 0 || k < 0) return P->error("algo.combinations() expects non-negative integers");
    if (k > n) { *out = P->integer(0); return true; }
    if (k > n - k) k = n - k;
    double result = 1;
    for (int64_t i = 1; i <= k; i++) result = result * (double)(n - k + i) / (double)i;
    *out = P->integer((int64_t)(result + 0.5));
    (void)vm;
    return true;
}

static bool f_permutations(VM* vm, int argc, Value* args, Value* out) {
    int64_t n;
    if (!P->get_int(argc, args, 0, "algo.permutations", &n)) return false;
    if (n < 0) return P->error("algo.permutations() expects a non-negative integer");
    uint64_t result = 1;
    for (int64_t i = 2; i <= n; i++) result *= (uint64_t)i;
    *out = P->integer((int64_t)result);
    (void)vm;
    return true;
}

static bool f_version(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = P->string("cpp_algo 1.0 (GCC " __VERSION__ ")");
    return true;
}

/* ------------------------------------------------------------ registration */

struct Entry {
    const char* name;
    NativeFn fn;
    int arity;
};

static const Entry ENTRIES[] = {
    { "binary_search", f_binary_search, 2 },
    { "lower_bound", f_lower_bound, 2 },
    { "upper_bound", f_upper_bound, 2 },
    { "is_sorted", f_is_sorted, 1 },
    { "lcs", f_lcs, 2 },
    { "lcs_length", f_lcs_length, 2 },
    { "knapsack", f_knapsack, 3 },
    { "coin_change", f_coin_change, 2 },
    { "lis", f_lis, 1 },
    { "lis_sequence", f_lis_sequence, 1 },
    { "bfs", f_bfs, 3 },
    { "dfs", f_dfs, 3 },
    { "topological_sort", f_topological_sort, 2 },
    { "dijkstra", f_dijkstra, 3 },
    { "floyd_warshall", f_floyd_warshall, 2 },
    { "is_bipartite", f_is_bipartite, 2 },
    { "connected_components", f_connected_components, 2 },
    { "matrix_mul", f_matrix_mul, 2 },
    { "matrix_transpose", f_matrix_transpose, 1 },
    { "matrix_identity", f_matrix_identity, 1 },
    { "matrix_add", f_matrix_add, 2 },
    { "dot", f_dot, 2 },
    { "hanoi", f_hanoi, 4 },
    { "n_queens", f_n_queens, 1 },
    { "combinations", f_combinations, 2 },
    { "permutations", f_permutations, 1 },
    { "version", f_version, 0 },
};

ISKRA_PLUGIN_EXPORT int iskra_plugin_init(VM* vm, const IskraPluginApi* api) {
    static iskra::Plugin plugin(vm, api);
    static std::string flat_names[sizeof(ENTRIES) / sizeof(ENTRIES[0])];
    P = &plugin;

    ObjMap* map = api->map_new(vm);
    Value map_value = iskra::detail::make_obj(map);
    api->push(vm, map_value);

    const int total = (int)(sizeof(ENTRIES) / sizeof(ENTRIES[0]));
    for (int i = 0; i < total; i++) {
        const Entry& entry = ENTRIES[i];
        Value key = plugin.string(entry.name);
        api->push(vm, key);
        Value fn = plugin.native(entry.name, entry.fn, entry.arity);
        api->push(vm, fn);
        api->map_set(vm, map, key, fn);
        api->pop(vm);
        api->pop(vm);

        flat_names[i] = std::string("algo_") + entry.name;
        api->define_native(vm, flat_names[i].c_str(), entry.fn, entry.arity);
    }

    api->pop(vm);
    api->define_global(vm, "algo", map_value);
    return 0;
}
