//
// server.cpp
// ~~~~~~~~~~
//
// Copyright (c) 2003-2026 Christopher M. Kohlhoff (chris at kohlhoff dot com)
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//

#include <ctime>
#include <exception>
#include <iostream>
#include <string>
#include <utility>
#include <boost/asio.hpp>
#include <cstring>
#include <sstream>
#include <deque>
#include <random>
#include <iomanip>

using boost::asio::ip::tcp;

enum ClientMode { NORMAL, PLAYING, WAITING, INGAME};
using namespace std::string_literals;
using Timer = boost::asio::steady_timer;

class Client : public std::enable_shared_from_this<Client> {
private:
    std::string name;
    int id, room_id;
    ClientMode mode;
    std::weak_ptr<Client> opponent;
    std::shared_ptr<Timer> waiting_timer;
    
    std::string setup_name(int k) 
    { 
        std::stringstream ss; 
        ss << "client" << k; 
        return ss.str(); 
    }
public:
    void set_waiting_timer(std::shared_ptr<Timer> timer) {
        waiting_timer = std::move(timer);
    }

    void cancel_waiting_timer() {
        if (waiting_timer)
            waiting_timer->cancel();
    }
    Client(int k) : name(setup_name(k)), id(k), mode{NORMAL}, room_id{-1} {}
    const std::string& get_name() const { return name; }
    ClientMode get_mode() const { return mode; }
    int get_room_id() const { return room_id; }
    std::weak_ptr<Client> get_opponent() const { return opponent; }
    void set_name(const std::string& name) { this->name = name; }
    void set_mode(ClientMode mode) { this->mode = mode; }
    void set_room_id(int id) { room_id = id; }
    void set_opponent(std::weak_ptr<Client> opponent) { this->opponent = opponent; }
    bool failed_connection() const { return opponent.lock() == nullptr; }
};
enum GridCell 
{
    MINE = -3
    , EMPTY
    , HIDDEN
    , OPEN
    , HINT_ONE
    , HINT_TWO
    , HINT_THREE
    , HINT_FOUR
    , HINT_FIVE
    , HINT_SIX
    , HINT_SEVEN
    , HINT_EIGHT
};

#define GRIDCELLMATCH(X, OUT) case X: { OUT << #X" "; break; }

class Room {
private:
    int id;
    std::weak_ptr<Client> client1, client2;
    bool turn, game_over;
    std::array<GridCell,100> hidden_grid, shown_grid;

    bool setup_turn()
    {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_int_distribution<> dist(true);
        return dist(gen);
    }
    void fill_hidden_grid()
    {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_int_distribution<> dist(0, 100);
        for(auto& cell : hidden_grid)
        {
            if(dist(gen) > 70)
            {
                cell = MINE;
            }
            else cell = EMPTY;
        }
    }
    int count_neighbors(int x, int y) const 
    {
        int neighbors = 0;
        if(x+1 < 10 and hidden_grid[y*10+x+1] == MINE)
        {
            neighbors++;
        }
        if(x-1 > -1 and hidden_grid[y*10+x-1] == MINE)
        {
            neighbors++;
        }
        if(y+1 < 10 and hidden_grid[(y+1)*10+x] == MINE)
        {
            neighbors++;
        }
        if(y-1 > -1 and hidden_grid[(y-1)*10+x] == MINE)
        {
            neighbors++;
        }
        if(x+1 < 10 and y+1 < 10 and hidden_grid[(y+1)*10+x+1] == MINE)
        {
            neighbors++;
        }
        if(x-1 > -1 and y+1 < 10 and hidden_grid[(y+1)*10+x-1] == MINE)
        {
            neighbors++;
        }
        if(x+1 < 10 and y-1 > -1 and hidden_grid[(y-1)*10+x+1] == MINE)
        {
            neighbors++;
        }
        if(x-1 > -1 and y-1 > -1 and hidden_grid[(y-1)*10+x-1] == MINE)
        {
            neighbors++;
        }


        return neighbors;
    }
public:
    Room(
        int id
        , std::weak_ptr<Client> client1
        , std::weak_ptr<Client> client2
    ) 
        : id(id)
        , client1(client1)
        , client2(client2)
        , turn{setup_turn()}
        , game_over{false}
    {
        std::fill(shown_grid.begin(), shown_grid.end(), HIDDEN);
        fill_hidden_grid();
    }
    int get_id() const { return id; }
    bool is_room_active() const { return client1.lock() != nullptr and client2.lock() != nullptr; }
    bool is_turn(const std::string& name) const 
    {
        if(not is_room_active()) return false;
        if(not turn and client1.lock()->get_name() == name)
        {
            return true;
        }
        else if(turn and client2.lock()->get_name() == name)
        {
            return true;
        }
        else return false;
    }
    std::string serialize_grid() const 
    {
        std::stringstream ss;
        for(int i = 0; i<10; i++)
        {
            for(int j = 0; j < 10; j++)
            {
                switch(shown_grid[i*10+j])
                {
                GRIDCELLMATCH(MINE,ss)
                GRIDCELLMATCH(HIDDEN,ss)
                GRIDCELLMATCH(OPEN,ss)
                GRIDCELLMATCH(HINT_ONE,ss)
                GRIDCELLMATCH(HINT_TWO,ss)
                GRIDCELLMATCH(HINT_THREE,ss)
                GRIDCELLMATCH(HINT_FOUR,ss)
                GRIDCELLMATCH(HINT_FIVE,ss)
                GRIDCELLMATCH(HINT_SIX,ss)
                GRIDCELLMATCH(HINT_SEVEN,ss)
                GRIDCELLMATCH(HINT_EIGHT,ss)
                default:
                    ss << "INVALID ";
                    break;
                }

            }
            ss << std::endl;
        }
        return ss.str();
    }
    std::string serialize_hidden_grid() const 
    {
        std::stringstream ss;
        for(int i = 0; i<10; i++)
        {
            for(int j = 0; j < 10; j++)
            {
                switch(hidden_grid[i*10+j])
                {
                case EMPTY:
                    ss << "EMPTY ";
                    break;
                case MINE:
                    ss << "MINE ";
                    break;
                default:
                    ss << "INVALID ";
                    break;
                }

            }
            ss << std::endl;
        }
        return ss.str();
    }
    void flip_turn() { turn = not turn; }
    bool is_game_over() { return game_over; }
    bool flip_cell(int x, int y)
    {
        int index = y*10+x;
        if(index >= 100 or x >= 10 or y >= 10 or x < 0 or y < 0) return false;
        else if(shown_grid[index] != HIDDEN) return false;
        else 
        {
            if(hidden_grid[index] == MINE)
            {
                shown_grid[index] = MINE;
                game_over = true;
            }
            else 
            {
                int cnt = count_neighbors(x,y);
                if(cnt == 0)
                {
                    if(x+1 < 10 )
                    {
                        flip_cell(x+1, y);
                    }
                    if(x-1 > -1 )
                    {
                        flip_cell(x-1, y);
                    }
                    if(y+1 < 10 )
                    {
                        flip_cell(x, y+1);
                    }
                    if(y-1 > -1 )
                    {
                        flip_cell(x, y-1);
                    }
                    if(x+1 < 10 and y+1 < 10)
                    {
                        flip_cell(x+1, y+1);
                    }
                    if(x-1 > -1 and y+1 < 10)
                    {
                        flip_cell(x-1, y+1);
                    }
                    if(x+1 < 10 and y-1 > -1)
                    {
                        flip_cell(x+1, y-1);
                    }
                    if(x-1 > -1 and y-1 > -1)
                    {
                        flip_cell(x-1, y-1);
                    }
                }
                shown_grid[index] = static_cast<GridCell>(cnt);
            }
            return true;
        }
    }

};

class RoomManager
{
private:
    std::vector<Room> rooms;
    RoomManager() = default;
    ~RoomManager() = default;

public:
    static RoomManager& get_instance() 
    {
        static RoomManager manager;
        return manager;
    }
    void add_room(const Room& room)
    {
        rooms.push_back(room);
    }
    bool is_room_active(int id) const 
    {
        for(int i = 0; i < rooms.size(); i++)
        {
            if(rooms[i].get_id() == id && rooms[i].is_room_active())
                return true;
        }
        return false;
    }
    std::optional<std::reference_wrapper<Room>> get_room(int id)
    {
        for(int i = 0; i < rooms.size(); i++)
        {
            if(rooms[i].get_id() == id)
                return rooms[i];
        }
        return std::nullopt;
    }
    void clean_up_rooms()
    {
        std::erase_if(rooms, [](const Room& r) {
            return not r.is_room_active(); 
        });
    }
    std::size_t get_number_of_rooms() const { return rooms.size(); }
    // 2. Delete copy and move operations to prevent duplication
    RoomManager(const RoomManager&) = delete;
    RoomManager& operator=(const RoomManager&) = delete;
    RoomManager(RoomManager&&) = delete;
    RoomManager& operator=(RoomManager&&) = delete;
};

class Queue 
{
private:
    std::deque<std::weak_ptr<Client>> q;
    std::mutex mtx;
    int room_id;
public:
    Queue() : room_id{-1} {};
    void enqueue(std::weak_ptr<Client> ptr)
    {
        std::lock_guard<std::mutex> lock(mtx);

        q.push_back(ptr);

        while (q.size() >= 2)
        {
            auto client1 = q.front().lock();
            q.pop_front();

            if (!client1)
                continue;

            auto client2 = q.front().lock();
            q.pop_front();

            if (!client2)
            {
                q.push_front(client1);
                break;
            }

            int id = ++room_id;

            client1->set_room_id(id);
            client2->set_room_id(id);
            Room room(id, client1, client2);
            RoomManager::get_instance().add_room(room);

            client1->set_opponent(client2);
            client2->set_opponent(client1);

            client1->set_mode(PLAYING);
            client2->set_mode(PLAYING);
            
            client1->cancel_waiting_timer();
            client2->cancel_waiting_timer();
        }
    }
};

std::string make_daytime_string()
{
    using namespace std; // For time_t, time and ctime;
    time_t now = time(0);
    return ctime(&now);
}

boost::asio::awaitable<void> serve(
    tcp::socket socket
    , int id
    , Queue& client_queue)
{
    std::shared_ptr<Client> client = std::make_shared<Client>(id);
    auto waiting_timer = std::make_shared<boost::asio::steady_timer>(
        co_await boost::asio::this_coro::executor
    );

    client->set_waiting_timer(waiting_timer);
    std::string message = make_daytime_string();
    char data_received[1024]{};

    for(;;)
    {
        if(client->get_mode() == NORMAL)
        {
            std::memset(&data_received, 0, 1024);
    
            auto [ec, n] = co_await socket.async_read_some(
                boost::asio::buffer(data_received),
                boost::asio::as_tuple(boost::asio::use_awaitable));
        
            std::cout.write(data_received, n);
            std::cout << std::endl;

            if(ec)
            {
                client = nullptr;
                break;
            }
        
            std::stringstream ss(data_received);
            std::string ins;

            ss >> ins;
    
            if(ins == "today")
            {
                co_await boost::asio::async_write(socket, boost::asio::buffer(message));
            }
            else if(ins == "set_name")
            {
                std::string name;
                ss >> name;
                if(name == "") throw std::invalid_argument("Invalid name");
                client->set_name(name);
                std::stringstream returnMessage;
                returnMessage << "Your name was set to '" << name << "'";
                co_await boost::asio::async_write(socket, boost::asio::buffer(returnMessage.str()));
            } 
            else if(ins == "get_number_of_rooms")
            {
                std::size_t rooms = RoomManager::get_instance().get_number_of_rooms();
                std::stringstream returnMessage;
                returnMessage << rooms;
                co_await boost::asio::async_write(socket, boost::asio::buffer(returnMessage.str()));
            }
            else if(ins == "get_name") 
            {
                co_await boost::asio::async_write(socket, boost::asio::buffer(client->get_name()));
            }
            else if( ins == "play")
            {
                co_await boost::asio::async_write(
                    socket
                    , boost::asio::buffer("Waiting...\n")
                );
                client->set_mode(WAITING);
                client_queue.enqueue(client->weak_from_this());

            }
            else if(ins == "exit" or ins == "quit")
            {
                co_await boost::asio::async_write(socket, boost::asio::buffer("GoodBye!"));
                RoomManager::get_instance().clean_up_rooms();
                break;
            }
            else {
                std::cout << "ins: " << ins << std::endl;
                co_await boost::asio::async_write(socket, boost::asio::buffer("Invalid instruction!"));
            }
        }
        else if(client->get_mode() == WAITING)
        {
            waiting_timer->expires_after(std::chrono::seconds(7));

            boost::system::error_code ec;

            co_await waiting_timer->async_wait(
                boost::asio::redirect_error(
                    boost::asio::use_awaitable, ec
                )
            );
            if (ec == boost::asio::error::operation_aborted)
                continue;

            if (ec)
                break;

            if (client->get_mode() != WAITING)
                continue;
            co_await boost::asio::async_write(
                socket
                , boost::asio::buffer("Waiting...\n")
            );
        }
        else if(client->get_mode() == PLAYING)
        {
            co_await boost::asio::async_write(
                socket
                , boost::asio::buffer("Start!\n")
            );
            client->set_mode(INGAME);
        }
        else if(client->get_mode() == INGAME)
        {
            std::memset(&data_received, 0, 1024);
    
            auto [ec, n] = co_await socket.async_read_some(
                boost::asio::buffer(data_received),
                boost::asio::as_tuple(boost::asio::use_awaitable));
        
            std::cout.write(data_received, n);
            std::cout << std::endl;

            if(ec){
                client = nullptr;
                RoomManager::get_instance().clean_up_rooms();
                break;
            }
        
            std::stringstream ss(data_received);
            std::string ins;

            ss >> ins;
            if(ins == "get_opponent_name")
            {
                auto room = RoomManager::get_instance().get_room(client->get_room_id());
                if(auto opponent = client->get_opponent().lock())
                {
                    co_await boost::asio::async_write(
                        socket
                        , boost::asio::buffer("Success! "s + opponent->get_name())
                    );
                }
                else if(room.has_value() and room.value().get().is_game_over())
                {
                    co_await boost::asio::async_write(
                        socket
                        , boost::asio::buffer("GameOver!")
                    );
                    client->set_mode(NORMAL);
                    continue;
                }
                else {
                    co_await boost::asio::async_write(
                        socket
                        , boost::asio::buffer("Failed!")
                    );
                    client->set_mode(NORMAL);
                    continue;
                }
            }
            else if(ins == "get_room_id")
            {
                int room_id = client->get_room_id();
                std::stringstream ss;
                ss << room_id;
                auto room = RoomManager::get_instance().get_room(room_id);

                if(client->failed_connection())
                {
                    co_await boost::asio::async_write(
                        socket
                        , boost::asio::buffer("Failed!")
                    );
                    client->set_mode(NORMAL);
                    continue;
                }
                else if(room.has_value() and room.value().get().is_game_over())
                {
                    co_await boost::asio::async_write(
                        socket
                        , boost::asio::buffer("GameOver!")
                    );
                    client->set_mode(NORMAL);
                    continue;
                }

                co_await boost::asio::async_write(
                    socket
                    , boost::asio::buffer(ss.str())
                );
            }
            else if(ins == "is_my_turn")
            {
                auto room = RoomManager::get_instance().get_room(client->get_room_id());
                if(room.has_value())
                {
                    std::stringstream ss;
                    ss << std::boolalpha << room.value().get().is_turn(client->get_name()) and not room.value().get().is_game_over();

                    if(client->failed_connection())
                    {
                        co_await boost::asio::async_write(
                            socket
                            , boost::asio::buffer("Failed!")
                        );
                        client->set_mode(NORMAL);
                        continue;
                    }
                    else if(room.value().get().is_game_over())
                    {
                        co_await boost::asio::async_write(
                            socket
                            , boost::asio::buffer("GameOver!")
                        );
                        client->set_mode(NORMAL);
                        continue;
                    }

                    co_await boost::asio::async_write(
                        socket
                        , boost::asio::buffer(ss.str())
                    );
                }
                else 
                {
                    co_await boost::asio::async_write(
                        socket
                        , boost::asio::buffer("Failed!")
                    );
                    client->set_mode(NORMAL);
                }
            }
            else if(ins == "serialize_hidden_grid")
            {
                auto room = RoomManager::get_instance().get_room(client->get_room_id());
                if(room.has_value())
                {
                    if(client->failed_connection())
                    {
                        co_await boost::asio::async_write(
                            socket
                            , boost::asio::buffer("Failed!")
                        );
                        client->set_mode(NORMAL);
                        continue;
                    }
                    else if(room.value().get().is_game_over())
                    {
                        co_await boost::asio::async_write(
                            socket
                            , boost::asio::buffer("GameOver!")
                        );
                        client->set_mode(NORMAL);
                        continue;
                    }
                    co_await boost::asio::async_write(
                        socket
                        , boost::asio::buffer(room.value().get().serialize_hidden_grid())
                    );

                }
                else 
                {
                    if(client->failed_connection())
                    {
                        co_await boost::asio::async_write(
                            socket
                            , boost::asio::buffer("Failed!")
                        );
                        client->set_mode(NORMAL);
                        continue;
                    }
                }
            }
            else if(ins == "serialize_grid")
            {
                auto room = RoomManager::get_instance().get_room(client->get_room_id());
                if(room.has_value())
                {
                    if(client->failed_connection())
                    {
                        co_await boost::asio::async_write(
                            socket
                            , boost::asio::buffer("Failed!")
                        );
                        client->set_mode(NORMAL);
                        continue;
                    }
                    else if(room.value().get().is_game_over())
                    {
                        co_await boost::asio::async_write(
                            socket
                            , boost::asio::buffer("GameOver!")
                        );
                        client->set_mode(NORMAL);
                        continue;
                    }
                    co_await boost::asio::async_write(
                        socket
                        , boost::asio::buffer(room.value().get().serialize_grid())
                    );

                }
                else 
                {
                    if(client->failed_connection())
                    {
                        co_await boost::asio::async_write(
                            socket
                            , boost::asio::buffer("Failed!")
                        );
                        client->set_mode(NORMAL);
                        continue;
                    }
                }
            }
            else if(ins == "flip_cell")
            {
                int x, y;
                ss >> x >> y;
                auto room = RoomManager::get_instance().get_room(client->get_room_id());
                if(room.has_value())
                {
                    if(client->failed_connection())
                    {
                        co_await boost::asio::async_write(
                            socket
                            , boost::asio::buffer("Failed!")
                        );
                        client->set_mode(NORMAL);
                        continue;
                    }
                    else if(room.value().get().is_game_over())
                    {
                        co_await boost::asio::async_write(
                            socket
                            , boost::asio::buffer("GameOver!")
                        );
                        client->set_mode(NORMAL);
                        continue;
                    }
                    if(room.value().get().flip_cell(x,y) and room.value().get().is_turn(client->get_name()))
                    {
                        std::stringstream returnMessage;
                        returnMessage << "Success! The cell (" << x << ',' << y<<") has been flipped!\n";
                        room.value().get().flip_turn();
                        co_await boost::asio::async_write(
                            socket
                            , boost::asio::buffer(returnMessage.str())
                        );
                    }
                    else {
                        std::stringstream returnMessage;
                        returnMessage << "Failed to flip the cell (" << x << '.' << y<<")!\n";
                        co_await boost::asio::async_write(
                            socket
                            , boost::asio::buffer(returnMessage.str())
                        );
                    }
                }

            }
            else if(ins == "exit" or ins == "quit")
            {
                co_await boost::asio::async_write(socket, boost::asio::buffer("GoodBye!"));
                RoomManager::get_instance().clean_up_rooms();
                break;
            }
            else 
            {
                auto room = RoomManager::get_instance().get_room(client->get_room_id());
                if(client->failed_connection())
                {
                    co_await boost::asio::async_write(
                        socket
                        , boost::asio::buffer("Failed!")
                    );
                    client->set_mode(NORMAL);
                    RoomManager::get_instance().clean_up_rooms();
                    continue;
                }
                else if(room.has_value() and room.value().get().is_game_over())
                {
                    co_await boost::asio::async_write(
                        socket
                        , boost::asio::buffer("GameOver!")
                    );
                    client->set_mode(NORMAL);
                    continue;
                }
                std::cout << "ins: " << ins << std::endl;
                co_await boost::asio::async_write(socket, boost::asio::buffer("Invalid instruction!"));
            }
        }
    }
    client = nullptr;
    RoomManager::get_instance().clean_up_rooms();

}

boost::asio::awaitable<void> listener()
{
    auto executor = co_await boost::asio::this_coro::executor;
    tcp::acceptor acceptor(executor, tcp::endpoint(tcp::v4(), 7777));

    int id = 0;

    Queue client_queue;

    for (;;)
    {
        tcp::socket socket = co_await acceptor.async_accept();
        boost::asio::co_spawn(
            executor
            , serve(std::move(socket), id++, std::ref(client_queue))
            , boost::asio::detached
        );

        
    }
}

int main()
{
  try
  {
    boost::asio::io_context io_context;

    boost::asio::co_spawn(io_context, listener(),
        [](std::exception_ptr e)
        {
          if (e)
            std::rethrow_exception(e);
        }
    );

    io_context.run();
  }
  catch (std::exception& e)
  {
    std::cerr << e.what() << std::endl;
  }

  return 0;
}

