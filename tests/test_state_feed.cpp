// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Le flux du tableau de bord (host/state_feed.h) et le registre des demandes (host/request_book.h), sans service ni
    modèle : huit pages au plus, le sommeil sans page, l'arrêt, les états d'une demande, les textes et les images coupés.
*/
#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>

#include "../common/engine_api.h"
#include "../host/request_book.h"
#include "../host/state_feed.h"

using namespace gulliver;
using namespace std::chrono_literals;

static int failures = 0;
static void check(bool ok, const char* what)
{
    std::printf("%s   %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

static void feed()
{
    std::atomic<int> made{0}, ticks{0};
    std::atomic<int> sign{0};
    state_feed f([&](bool tick) { if (tick) ++ticks; return std::to_string(++made); }, [&]() { return std::to_string(sign.load()); });
    std::this_thread::sleep_for(200ms);
    check(made == 0, "no snapshot is made without a page");

    bool all = true;
    for (int i = 0; i < state_feed::most; ++i) all = f.subscribe() && all;
    check(all && !f.subscribe(), "eight pages are served, the ninth is refused");
    f.unsubscribe();
    check(f.subscribe(), "a page that leaves gives its place");

    uint64_t seen = 0, other = 0;
    const auto first = f.next(seen, 2s), same = f.next(other, 2s);
    check(first && same && first == same, "the pages read the same snapshot");
    ++sign;
    const auto before = std::chrono::steady_clock::now();
    check(f.next(seen, 2s) && std::chrono::steady_clock::now() - before < 500ms, "a change is pushed before the next second");
    const int had = ticks;
    std::this_thread::sleep_for(2100ms);
    check(ticks - had >= 1 && ticks - had <= 3, "one tick a second");
    const uint64_t slow = seen;
    f.next(seen, 0ms);
    check(seen > slow + 1, "a slow page skips to the last snapshot");

    for (int i = 0; i < state_feed::most; ++i) f.unsubscribe();
    std::this_thread::sleep_for(300ms);
    const int asleep = made;
    std::this_thread::sleep_for(1300ms);
    check(made == asleep, "the thread sleeps once the last page left");

    f.subscribe();
    std::thread waiting([&]() { uint64_t s = UINT64_MAX; check(!f.next(s, 10s), "the stop ends a waiting page"); });
    std::this_thread::sleep_for(100ms);
    const auto stop = std::chrono::steady_clock::now();
    f.stop();
    waiting.join();
    check(std::chrono::steady_clock::now() - stop < 1s, "the stop does not wait");
    check(!f.subscribe(), "no page is served after the stop");
}

static json question(const std::string& text)
{
    json m = json::object(), list = json::array(), r = json::object();
    m["role"] = "user";
    m["content"] = text;
    list.push_back(m);
    r["model"] = "m";
    r["messages"] = list;
    return r;
}

static void book()
{
    request_book b;
    json done = json::object(), usage = json::object(), timings = json::object();
    usage["prompt_tokens"] = 100;
    usage["cached_tokens"] = 20;
    usage["completion_tokens"] = 9;
    timings["prompt_per_second"] = 500.0;
    timings["generation_per_second"] = 50.0;
    done["finish_reason"] = "stop";
    done["usage"] = usage;
    done["timings"] = timings;

    auto a = b.open("m", "chat", true, question("Bonjour"));
    a->engine_id(77);
    check(b.of_engine(77)["origin"].as_string() == "chat" && b.of_engine(78).is_null(), "a request is found by its number in the engine");
    a->event(GULLIVER_EVENT_REASONING, "je pense");
    a->event(GULLIVER_EVENT_CONTENT, "Salut");
    check(b.detail(1)["state"].as_string() == "active" && b.detail(1)["answer"].as_string() == "Salut", "an active request shows what is written");
    const uint64_t revision = b.revision();
    a->done(done);
    const json d = b.detail(1);
    check(b.revision() > revision && d["state"].as_string() == "done" && d["thinking"].as_string() == "je pense"
        && d["private"].as_bool() && d["generated_tokens"].as_int() == 9, "a finished request keeps its texts and its numbers");
    check(b.list(false)["best"]["generation_per_second"].as_double() == 50.0, "the best rate is kept");
    check(!b.list(false)["requests"][size_t{0}].contains("question") && b.list(true)["requests"][size_t{0}]["question"].as_string() == "Bonjour",
        "the questions are listed on demand only");

    b.open("m", "api", false, question("x"));
    check(b.detail(2)["state"].as_string() == "cancelled", "a request left without an end is interrupted");
    b.open("m", "api", false, question("x"))->fail("internal", "raté");
    check(b.detail(3)["state"].as_string() == "error" && b.detail(3)["error_message"].as_string() == "raté", "an error is kept with its message");

    std::string e;
    for (int i = 0; i < 15000; ++i) e += "é";
    b.open("m", "api", false, question("a" + e));
    const std::string cut = b.detail(4)["question"].as_string();
    check(cut.size() < 20010 && cut.compare(cut.size() - 5, 5, "é…") == 0, "a long text is cut between two characters");
    b.open("m", "api", false, question("data:image/png;base64," + std::string(5000, 'A')));
    check(b.detail(5)["request"]["messages"][size_t{0}]["content"].as_string() == "data:image/png (5022 octets)", "an image is replaced by its size");
    json big = question("x");
    for (int i = 0; i < 100; ++i) big["messages"].push_back(question(std::string(10000, 'b'))["messages"][size_t{0}]);
    b.open("m", "api", false, big);
    check(b.detail(6)["request"].dump().size() < 300 * 1024, "a whole request stays bounded");

    auto old = b.open("m", "chat", false, question("longue"));
    for (int i = 0; i < 150; ++i) b.open("m", "api", false, question("y"));
    check(b.list(false)["requests"].size() == request_book::kept && b.detail(1).is_null(), "a hundred requests are kept");
    check(b.detail(7)["state"].as_string() == "active", "an active request is never dropped");
}

int main()
{
    feed();
    book();
    std::printf(failures ? "%d failed\n" : "all checks passed\n", failures);
    return failures ? 1 : 0;
}
