#include "room.h"
#include "client.h"
#include "utils.h"
#include <asio/error.hpp>
#include <memory>

using namespace dj;

static Ms GetCurrentTime() {
    return std::chrono::duration_cast<Ms>(
        std::chrono::system_clock::now().time_since_epoch());
}

Room::Room(asio::io_context &timer_ioc)
    : playing_(true), timer_(timer_ioc), sweep_timer_(timer_ioc) {
    ScheduleSweep();
}

Room::~Room() {
    timer_.cancel();
    sweep_timer_.cancel();
    for (auto &[_, client] : clients_) {
        client->Close("Room has been closed");
    }
}

void Room::AddClient(crow::websocket::connection &conn) {
    std::lock_guard _(mutex_);
    clients_.try_emplace(&conn, std::make_unique<Client>(&conn));
    GreetLocked(conn);
}

void Room::RemoveClient(crow::websocket::connection *conn) {
    std::lock_guard _(mutex_);
    clients_.erase(conn);
    // Notify remaining clients that someone leaved
    SendViewersLocked();
}

void Room::GreetLocked(crow::websocket::connection &conn) {
    // When a client join the room:
    if (playing_)
        SendSyncLocked(conn); // Synchronize it
    SendQueueLocked(conn);    // Send it the queue
    SendViewersLocked();      // Tell everybody than someone joined

    // TODO: a dedicated greet message would be better
    // Currently if a client joins a paused room, it will see the video playing
}

void Room::Touch(crow::websocket::connection *conn) {
    std::lock_guard _(mutex_);
    if (auto it = clients_.find(conn); it != clients_.end())
        it->second->Touch();
}

void Room::Add(const Video &video) {
    std::lock_guard _(mutex_);
    queue_.push_back(video);
    SendQueueLocked();
}

void Room::Delete(const std::size_t &index) {
    std::lock_guard _(mutex_);
    if (index >= queue_.size())
        return;
    queue_.erase(queue_.begin() + index);
    SendQueueLocked();
}

void Room::Clear() {
    std::lock_guard _(mutex_);
    queue_.clear();
    SendQueueLocked();
}

void Room::Next() {
    std::lock_guard _(mutex_);
    // TODO: Make a better idle state
    if (clients_.size() == 0)
        return;

    start_time_ = GetCurrentTime();
    if (!queue_.empty()) {
        current_video_ = queue_[0];
        queue_.pop_front();
    }

    timer_.expires_after(current_video_.duration);
    timer_.async_wait([this](const asio::error_code &ec) { Next(ec); });

    // Synchronize all clients
    SendSyncLocked();
    SendQueueLocked();
}

void Room::Next(const asio::error_code &ec) {
    if (ec)
        return;
    CROW_LOG_INFO << "Automatic queue pulling";
    Next();
}

void Room::Pause() {
    std::lock_guard _(mutex_);
    playing_ = !playing_;
    if (playing_) {
        start_time_ = GetCurrentTime() - elapsed_time_;
        timer_.expires_after(current_video_.duration - elapsed_time_);
        timer_.async_wait([this](const asio::error_code &ec) { Next(ec); });
        // Resume clients with a "sync" event
        SendSyncLocked();
    } else {
        // Save the elapsed time for resuming later
        elapsed_time_ = GetCurrentTime() - start_time_;
        // Stop the automatic queue pulling
        timer_.cancel();
        // Pause clients with a "pause" event
        SendPauseLocked();
    }
}

void Room::Reorder(const std::vector<int64_t> &q_permut) {
    std::lock_guard _(mutex_);
    // TODO: use std:transform
    std::deque<dj::Video> new_queue;
    for (const auto &idx : q_permut) {
        new_queue.emplace_back(queue_[idx]);
    }
    queue_ = std::move(new_queue);
    SendQueueLocked();
}

void Room::SendViewersLocked() { Broadcast(msg::Viewers(clients_.size())); }

void Room::SendQueueLocked() { Broadcast(msg::Queue(queue_)); }

void Room::SendQueueLocked(crow::websocket::connection &conn) {
    auto msg = msg::Queue(queue_);
    conn.send_text(msg.Serialize());
}

void Room::SendQueueLocked(Client &client) { SendQueueLocked(client.conn()); }

void Room::SendSyncLocked() {
    auto elapsed_time = GetCurrentTime() - start_time_;
    auto msg = msg::Sync(current_video_, elapsed_time);
    Broadcast(msg);
}

void Room::SendSyncLocked(crow::websocket::connection &conn) {
    auto elapsed_time = GetCurrentTime() - start_time_;
    auto msg = msg::Sync(current_video_, elapsed_time);
    conn.send_text(msg.Serialize());
}

void Room::SendSyncLocked(Client &client) { SendSyncLocked(client.conn()); }

void Room::SendPauseLocked() { Broadcast(msg::Pause()); }

void Room::Broadcast(const msg::OutMessage &msg) {
    for (auto &[_, client] : clients_) {
        client->conn().send_text(msg.Serialize());
    }
}

void Room::ScheduleSweep() {
    sweep_timer_.expires_after(kSweepInterval);
    sweep_timer_.async_wait([this](const asio::error_code &ec) { Sweep(ec); });
}

void Room::Sweep(const asio::error_code &ec) {
    if (ec == asio::error::operation_aborted)
        return;

    CROW_LOG_INFO << "Sweeping inactive clients";

    bool removed = false;

    {
        std::lock_guard<std::mutex> _(mutex_);
        const auto now = Clock::now();
        for (auto it = clients_.begin(); it != clients_.end();) {
            if (it->second->IsExpired(now, kClientTimeout)) {
                CROW_LOG_INFO << "Close unactive client: "
                              << &(it->second->conn());
                it->second->Close("timeout");
                it = clients_.erase(it);
                removed = true;
            } else {
                it++;
            }
        }
    }
    if (removed)
        SendViewersLocked();
    ScheduleSweep();
}
