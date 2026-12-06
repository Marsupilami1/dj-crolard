#include "room_manager.h"
#include <memory>

using namespace dj;

RoomManager::RoomManager(asio::io_context *ioc, dj::YtApi &yt)
    : yt_(yt), ioc_(ioc) {};

void RoomManager::AddClient(const std::string &name,
                            crow::websocket::connection *conn) {
    if (name.empty())
        return;
    auto room = GetRoom(name);

    if (room == nullptr) {
        // The room does not exist, create it
        CreateRoom(name);
        room = GetRoom(name);
    }

    conn_rooms_[conn] = name;
    room->AddClient(*conn);
}

void RoomManager::RemoveClient(crow::websocket::connection &conn) {
    // Do not try to read conn
    auto room = GetRoom(&conn);
    room->RemoveClient(&conn);
    conn_rooms_.erase(&conn);

    if (room->IsEmpty()) {
        CROW_LOG_INFO << "Closing room " << room->name();
        rooms_.erase(room->name());
    }
}

void RoomManager::HandleMessage(crow::websocket::connection &conn,
                                const crow::json::rvalue &req) {
    auto room = GetRoom(&conn);

    // Client is alive
    crow::json::rvalue payload = req["payload"];

    // Message dispatch
    if (req["message"] == "ping")
        return;
    if (req["message"] == "add") {
        const std::string video_id = payload.s();
        CROW_LOG_INFO << "Adding video: " << video_id;

        // Fetch video info from the youtube API
        auto info = yt_.Video(video_id);
        if (!info) {
            CROW_LOG_INFO << "Failed to get video info for " << video_id;
            return;
        }

        dj::Video video = info.value();
        room->Add(video);
        return;
    }
    if (req["message"] == "search") {
        std::string query = payload.s();
        CROW_LOG_INFO << "Search: " << query;

        // TODO: Let the client perform the yt search

        // Currently, we do not relate this logic to the room
        // session, that's why we send the message here and not via
        // the room class
        auto results = yt_.Search(query);
        if (!results) {
            CROW_LOG_INFO << "Failed to perform yt search";
            auto msg = dj::msg::SearchResponse(); // empty response
            conn.send_text(msg.Serialize());
            return;
        }
        auto msg = dj::msg::SearchResponse(results.value());
        conn.send_text(msg.Serialize());
        return;
    }
    if (req["message"] == "delete") {
        const std::size_t index = payload.i();
        CROW_LOG_INFO << "Deleting video: " << index;
        room->Delete(index);
        return;
    }
    if (req["message"] == "next") {
        CROW_LOG_INFO << "Next video";
        room->Next();
        return;
    }
    if (req["message"] == "pause") {
        // "pause" event can also resume the video
        CROW_LOG_INFO << "Pause";
        room->Pause();
        return;
    }
    if (req["message"] == "clear") {
        CROW_LOG_INFO << "Clearing queue";
        room->Clear();
        return;
    }
    if (req["message"] == "reorder_queue") {
        auto lo = payload.lo();
        std::vector<int64_t> q_permut;
        q_permut.reserve(lo.size());
        std::transform(lo.begin(), lo.end(), std::back_inserter(q_permut),
                       [](const auto &item) -> int64_t { return item.i(); });
        CROW_LOG_INFO << "Reordering queue";
        room->Reorder(q_permut);
        return;
    }
    CROW_LOG_WARNING << "Received unknown message: " << req["message"];
}

crow::json::wvalue RoomManager::GetSummary() const {
    std::vector<crow::json::wvalue> rooms;

    for (const auto &[name, room] : rooms_) {
        crow::json::wvalue room_info = {};
        room_info["name"] = room->name();
        room_info["clients"] = room->ClientCount();
        Video current_video = room->current_video();
        room_info["video_title"] = current_video.title;
        room_info["thumbnail"] = current_video.thumbnail;
        rooms.push_back(room_info);
    }

    crow::json::wvalue ctx{{"rooms", rooms}};
    return ctx;
}

Room *RoomManager::GetRoom(crow::websocket::connection *conn) {
    return GetRoom(conn_rooms_[conn]);
}

Room *RoomManager::GetRoom(const std::string &name) {
    if (!rooms_.contains(name)) {
        return nullptr;
    }
    return rooms_[name].get();
}

void RoomManager::CreateRoom(const std::string &name) {
    CROW_LOG_INFO << "Creating room " << name;
    auto room = std::make_unique<Room>(name, *ioc_);
    rooms_[name] = std::move(room);
}
