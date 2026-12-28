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

using boost::asio::ip::tcp;

enum ClientMode { NORMAL, PLAYING, WAITING, INGAME};
using namespace std::string_literals;

class Client : public std::enable_shared_from_this<Client> {
private:
    std::string name;
    int id, room_id;
    ClientMode mode;
    std::weak_ptr<Client> opponent;
    // tcp::socket socket;
    std::string setup_name(int k) 
    { 
        std::stringstream ss; 
        ss << "client" << k; 
        return ss.str(); 
    }
public:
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

            client1->set_opponent(client2);
            client2->set_opponent(client1);

            client1->set_mode(PLAYING);
            client2->set_mode(PLAYING);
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
            else if(ins == "exit")
            {
                co_await boost::asio::async_write(socket, boost::asio::buffer("GoodBye!"));
                break;
            }
            else {
                std::cout << "ins: " << ins << std::endl;
                co_await boost::asio::async_write(socket, boost::asio::buffer("Invalid instruction!"));
            }
        }
        else if(client->get_mode() == WAITING)
        {
            boost::asio::steady_timer timer(
                co_await boost::asio::this_coro::executor
            );

            timer.expires_after(std::chrono::seconds(7));

            co_await timer.async_wait(boost::asio::use_awaitable);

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
                break;
            }
        
            std::stringstream ss(data_received);
            std::string ins;

            ss >> ins;
            if(ins == "get_opponent_name")
            {
                if(auto opponent = client->get_opponent().lock())
                {
                    co_await boost::asio::async_write(
                        socket
                        , boost::asio::buffer("Success! "s + opponent->get_name())
                    );
                }
                else {
                    co_await boost::asio::async_write(
                        socket
                        , boost::asio::buffer("Failed!")
                    );
                    break;
                }
            }
            else if(ins == "get_room_id")
            {
                int room_id = client->get_room_id();
                std::stringstream ss;
                ss << room_id;

                if(client->failed_connection())
                {
                    co_await boost::asio::async_write(
                        socket
                        , boost::asio::buffer("Failed!")
                    );
                    client->set_mode(NORMAL);
                    continue;
                }

                co_await boost::asio::async_write(
                    socket
                    , boost::asio::buffer(ss.str())
                );
            }
            else if(ins == "exit" or ins == "quit")
            {
                co_await boost::asio::async_write(socket, boost::asio::buffer("GoodBye!"));
                break;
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
                std::cout << "ins: " << ins << std::endl;
                co_await boost::asio::async_write(socket, boost::asio::buffer("Invalid instruction!"));
            }
        }
    }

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

