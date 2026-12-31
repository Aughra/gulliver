// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#include "state_feed.h"

#include "../common/log.h"

namespace gulliver
{
    state_feed::state_feed(std::function<std::string(bool)> snapshot, std::function<std::string()> signature)
        : snapshot_(std::move(snapshot)), signature_(std::move(signature))
    {
    }

    state_feed::~state_feed()
    {
        stop();
        if (thread_.joinable()) thread_.join();
    }

    bool state_feed::subscribe()
    {
        std::lock_guard<std::mutex> lock(m_);
        if (stop_ || pages_ >= most) return false;
        // Le dernier instantané d'avant le sommeil serait un état passé.
        if (++pages_ == 1) last_.reset();
        if (!thread_.joinable()) thread_ = std::thread([this]() { run(); });
        wake_.notify_all();
        return true;
    }

    void state_feed::unsubscribe()
    {
        std::lock_guard<std::mutex> lock(m_);
        --pages_;
    }

    std::shared_ptr<const std::string> state_feed::next(uint64_t& seen, std::chrono::milliseconds timeout)
    {
        std::unique_lock<std::mutex> lock(m_);
        news_.wait_for(lock, timeout, [&]() { return stop_ || (last_ && number_ > seen); });
        if (stop_ || !last_ || number_ <= seen) return nullptr;
        seen = number_;
        return last_;
    }

    void state_feed::stop()
    {
        {
            std::lock_guard<std::mutex> lock(m_);
            stop_ = true;
        }
        wake_.notify_all();
        news_.notify_all();
    }

    void state_feed::run()
    {
        using clock = std::chrono::steady_clock;
        std::string signature;
        auto due = clock::now();
        for (;;)
        {
            {
                std::unique_lock<std::mutex> lock(m_);
                if (pages_ == 0)
                {
                    wake_.wait(lock, [&]() { return stop_ || pages_ > 0; });
                    due = clock::now();
                }
                else if (last_)
                    wake_.wait_for(lock, std::chrono::milliseconds(100), [&]() { return stop_; });
                if (stop_) return;
            }
            try
            {
                const auto now = clock::now();
                const bool tick = now >= due;
                std::string current = signature_();
                if (!tick && current == signature) continue;
                signature = std::move(current);
                // Un retard ne se rattrape pas en rafale.
                if (tick) due = std::max(due + std::chrono::seconds(1), now + std::chrono::milliseconds(500));
                auto text = std::make_shared<const std::string>(snapshot_(tick));
                std::lock_guard<std::mutex> lock(m_);
                last_ = std::move(text);
                ++number_;
            }
            catch (const std::exception& e)
            {
                log_warning(std::string("state: ") + e.what());
                std::unique_lock<std::mutex> lock(m_);
                wake_.wait_for(lock, std::chrono::seconds(1), [&]() { return stop_; });
            }
            news_.notify_all();
        }
    }
}
