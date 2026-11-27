#include "crow_all.h"
#include "room_manager.h"
#include "ytapi.h"

#include <asio/steady_timer.hpp>
#include <cpr/cpr.h>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

std::string LoadApiKey() {
    const char *env_key = std::getenv("YT_API_KEY");
    if (env_key != nullptr && std::strlen(env_key) > 0) {
        return std::string(env_key);
    }

    const char *env_path = std::getenv("YT_API_KEY_FILE");
    std::string key_file =
        env_path != nullptr ? std::string(env_path) : "api-key.txt";

    std::ifstream file(key_file);
    if (!file.is_open()) {
        CROW_LOG_ERROR << "Failed to open API key file: " << key_file;
        CROW_LOG_ERROR << "Set YT_API_KEY environment variable or "
                          "YT_API_KEY_FILE to specify a file path";
        return "";
    }

    std::string key;
    std::getline(file, key);
    return key;
}

int main(int argc, char *argv[]) {
    asio::io_context ioc;
    auto work = asio::make_work_guard(ioc);
    std::string yt_api_key = LoadApiKey();
    if (yt_api_key.empty()) {
        return 1;
    }
    dj::YtApi yt(yt_api_key);
    dj::RoomManager room_manager(&ioc, yt);

    crow::SimpleApp app;

    CROW_LOG_INFO << "Starting Server";

    crow::mustache::set_global_base("templates");

    CROW_ROUTE(app, "/")([](const crow::request &, crow::response &res) {
        // TODO: current index must become jukebox and be templated by the room
        // name
        // TODO: Write a brand new index.html displaying rooms, with character
        // customization, nickname etc
        res.set_static_file_info("public/index.html");
        res.end();
    });

    CROW_ROUTE(app,
               "/room/<string>")([](const crow::request &, crow::response &res,
                                    const std::string &room_name) {
        // TODO: current index must become jukebox and be templated by the room
        // name
        // TODO: Write a brand new index.html displaying rooms, with character
        // customization, nickname etc
        res.set_static_file_info("public/jukebox.html");
        res.end();
    });

    CROW_ROUTE(app,
               "/style.css")([](const crow::request &, crow::response &res) {
        res.set_static_file_info("public/style.css");
        res.end();
    });

    CROW_ROUTE(app,
               "/client.js")([](const crow::request &, crow::response &res) {
        res.set_static_file_info("public/client.js");
        res.end();
    });

    CROW_ROUTE(app,
               "/favicon.ico")([](const crow::request &, crow::response &res) {
        res.set_static_file_info("public/favicon.ico");
        res.end();
    });

    // The jukebox is served at /room/name, but all the websockets are on
    // /ws?room=name. The query string is used to connect the client to the
    // right rooom.
    CROW_WEBSOCKET_ROUTE(app, "/ws")
        .onaccept([&](const crow::request &req, void **userdata) {
            std::vector<std::string> keys = req.url_params.keys();
            if (std::find(keys.begin(), keys.end(), "room") == keys.end()) {
                // The room identifier is missing, refuse the connection
                return false;
            }
            std::string *room_name = new std::string();
            *room_name = req.url_params.get("room");
            // store the room name in the userdata field of the request
            *userdata = reinterpret_cast<void *>(room_name);
            return true;
        })
        .onopen([&](crow::websocket::connection &conn) {
            if (conn.userdata() == nullptr) {
                conn.close("Internal error, room name is missing");
            }
            std::string *room_name_ =
                reinterpret_cast<std::string *>(conn.userdata());
            std::string room_name(*room_name_);
            conn.userdata(nullptr);
            delete room_name_;

            CROW_LOG_INFO << "Weosocket open (" << conn.get_remote_ip() << ") "
                          << room_name;

            room_manager.AddClient(room_name, &conn);
        })
        .onclose([&](crow::websocket::connection &conn,
                     const std::string &reason, uint16_t with_status_code) {
            CROW_LOG_INFO << "Websocket close";
            room_manager.RemoveClient(conn);
        })
        .onmessage([&](crow::websocket::connection &conn,
                       const std::string &message, bool is_binary) {
            CROW_LOG_DEBUG << "Websocket message (" << conn.get_remote_ip()
                           << ")";
            crow::json::rvalue req = crow::json::load(message);
            room_manager.HandleMessage(conn, req);
        });

    std::thread timer_thread([&]() { ioc.run(); });
    app.port(8000).multithreaded().run();

    ioc.stop();
    timer_thread.join();

    return 0;
}
