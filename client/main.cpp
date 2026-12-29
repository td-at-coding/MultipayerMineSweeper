//
// client.cpp
// ~~~~~~~~~~
//
// Copyright (c) 2003-2026 Christopher M. Kohlhoff (chris at kohlhoff dot com)
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//

#include <array>
#include <iostream>
#include <boost/asio.hpp>
#include <cstring>

using boost::asio::ip::tcp;

enum GameState {NORMAL, PLAYING, WAITING};

boost::asio::awaitable<void> read_loop(tcp::socket& socket) {
    std::string msg;
    char data[1024];
	GameState mode = NORMAL;
    for (;;) {
        if(mode == NORMAL)
		{
			std::memset(&data, 0, 1024);
			std::cout << "minesweeper> ";
			std::getline(std::cin, msg);
			co_await boost::asio::async_write(socket, boost::asio::buffer(msg));
	
			auto [ec, n] = co_await socket.async_read_some(
				boost::asio::buffer(data),
				boost::asio::as_tuple(boost::asio::use_awaitable)
			);

			auto it = std::find(std::begin(data), std::end(data), '\0');
			*it = ' ';
			std::cout.write(data, n);
			std::cout << std::endl;
			
			if (ec) break;
			
            std::stringstream ss(data);
            std::string res, res2;

            ss >> res >> res2;
			std::cout <<"res = "<< res << ", res2 = " << res2 << std::endl;
			if(res == "GoodBye!")
			{
				break;
			}
			else if(res == "Start!" or res2 == "Start!")
			{
				mode = PLAYING;
			}
			else if(res == "Waiting...")
			{
				mode = WAITING;
			}


		}
		else if(mode == WAITING)
		{
			std::memset(&data, 0, 1024);
			auto [ec, n] = co_await socket.async_read_some(
				boost::asio::buffer(data),
				boost::asio::as_tuple(boost::asio::use_awaitable)
			);
			std::cout.write(data, n);
			std::cout << std::endl;
			
			if (ec) break;

            std::stringstream ss(data);
            std::string res, res2;
			
			ss >> res >> res2;
			std::cout <<"res = "<< res << ", res2 = " << res2 << std::endl;
			if(res == "Start!" or res2 == "Start!")
			{
				mode = PLAYING;
			}
		}
		else if(mode == PLAYING) 
		{
			std::memset(&data, 0, 1024);
			std::cout << "minesweeper (PlayMode)> ";
			std::getline(std::cin, msg);
			
			co_await boost::asio::async_write(socket, boost::asio::buffer(msg));
			
			auto [ec, n] = co_await socket.async_read_some(
				boost::asio::buffer(data),
				boost::asio::as_tuple(boost::asio::use_awaitable)
			);
			std::cout.write(data, n);
			std::cout << std::endl;

            std::stringstream ss(data);
            std::string res;

			ss >> res;
			std::cout << res << std::endl;
			if(res == "Failed!")
			{
				mode = NORMAL;
			}
			else if(res == "GoodBye!")
			{
				break;
			}
			
		}
    }
}



int main()
{
  try
  {

    boost::asio::io_context io_context;

    tcp::resolver resolver(io_context);
    tcp::resolver::results_type endpoints =
      resolver.resolve("127.0.0.1", "7777");

    tcp::socket socket(io_context);
    boost::asio::connect(socket, endpoints);

    boost::asio::co_spawn(io_context, read_loop(socket), boost::asio::detached);

    io_context.run();
  }
  catch (std::exception& e)
  {
    std::cerr << e.what() << std::endl;
  }

  return 0;
}