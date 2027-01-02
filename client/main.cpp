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
#include <thread>
#include <SFML/Graphics.hpp>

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


using boost::asio::ip::tcp;

enum GameState {DISCONNECTED, NORMAL, PLAYING, WAITING};

GameState mode = DISCONNECTED;

enum class InputType
{
	WAITING
	, PLAY
	, GET_NAME
	, GET_OPPONENT_NAME
	, GET_SHOWN_GRID
	, GET_HIDDEN_GRID
	, EXIT
};

class Input
{
private:
	Input() 
		: inputType{InputType::WAITING}
		, messageReceived{}
	{}
	~Input() = default;
	InputType inputType;
	std::string callbackMessage;
	mutable bool messageReceived;
public:
	static Input& getInstance() 
	{
		static Input input;
		return input;
	}

	void setInputType(InputType inputType) { this->inputType = inputType; }
	InputType getInputType() const { return inputType; }
	void setCallbackMessage(const std::string& callbackMessage) { this->callbackMessage = callbackMessage; messageReceived = true; }
	const std::string& getCallbackMessage() const { messageReceived = false; return callbackMessage; }
	bool hasMessageReceived() const { return messageReceived; }


    // 2. Delete copy and move operations to prevent duplication
    Input(const Input&) = delete;
    Input& operator=(const Input&) = delete;
    Input(Input&&) = delete;
    Input& operator=(Input&&) = delete;
};

boost::asio::awaitable<void> read_loop(tcp::socket& socket) {
    std::string msg;
    char data[1024];
	mode = NORMAL;
	Input& input = Input::getInstance();
    for (;;) {
        if(mode == NORMAL)
		{
			if(input.getInputType() == InputType::WAITING)
			{
				continue;
			}
			else if(input.getInputType() == InputType::PLAY)
			{
				msg = "play";
			}
			else if(input.getInputType() == InputType::GET_NAME)
			{
				msg = "get_name";
			}
			else if(input.getInputType() == InputType::EXIT)
			{
				msg = "exit";
			}
			std::memset(&data, 0, 1024);
			co_await boost::asio::async_write(socket, boost::asio::buffer(msg));
	
			auto [ec, n] = co_await socket.async_read_some(
				boost::asio::buffer(data),
				boost::asio::as_tuple(boost::asio::use_awaitable)
			);

			auto it = std::find(std::begin(data), std::begin(data)+n, '\0');
			*it = ' ';
			if(input.getInputType() == InputType::GET_NAME)
			{
				input.setCallbackMessage({std::begin(data), std::begin(data)+n});
				input.setInputType(InputType::WAITING);
			}
			std::cout.write(data, n);
			std::cout << std::endl;
			
			if (ec) break;
			
            std::stringstream ss(data);
            std::string res, res2;

            ss >> res >> res2;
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
			if(input.getInputType() == InputType::EXIT)
			{
				break;
			}
			std::memset(&data, 0, 1024);
			auto [ec, n] = co_await socket.async_read_some(
				boost::asio::buffer(data),
				boost::asio::as_tuple(boost::asio::use_awaitable)
			);
			auto it = std::find(std::begin(data), std::begin(data)+n, '\0');
			*it = ' ';
			std::cout.write(data, n);
			std::cout << std::endl;
			
			if (ec) break;

            std::stringstream ss(data);
            std::string res, res2;
			
			ss >> res >> res2;
			if(res == "Start!" or res2 == "Start!")
			{
				mode = PLAYING;
			}
		}
		else if(mode == PLAYING) 
		{
			// std::cout << "minesweeper (PlayMode)> ";
			// std::getline(std::cin, msg);
			if(input.getInputType() == InputType::WAITING)
				continue;
			else if(input.getInputType() == InputType::GET_OPPONENT_NAME)
			{
				msg = "get_opponent_name";
			}
			else if(input.getInputType() == InputType::GET_SHOWN_GRID)
			{
				msg = "serialize_shown_grid";
			}
			else if(input.getInputType() == InputType::GET_HIDDEN_GRID)
			{
				msg = "serialize_hidden_grid";
			}
			else if(input.getInputType() == InputType::EXIT)
			{
				msg = "quit";
			}
			else continue;
			
			std::memset(&data, 0, 1024);
			co_await boost::asio::async_write(socket, boost::asio::buffer(msg));
			
			auto [ec, n] = co_await socket.async_read_some(
				boost::asio::buffer(data),
				boost::asio::as_tuple(boost::asio::use_awaitable)
			);
			std::cout.write(data, n);
			std::cout << std::endl;
			if(
				input.getInputType() == InputType::GET_OPPONENT_NAME
				or input.getInputType() == InputType::GET_SHOWN_GRID
				or input.getInputType() == InputType::GET_HIDDEN_GRID
			)
			{
				input.setCallbackMessage({std::begin(data), std::begin(data)+n});
				input.setInputType(InputType::WAITING);
			}

            std::stringstream ss(data);
            std::string res;

			ss >> res;
			if(res == "Failed!" or res == "GameOver!")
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

	std::jthread thread([&io_context]{
		io_context.run();
	});

	sf::RenderWindow window(sf::VideoMode(sf::Vector2u{800, 600}),"MultiplayerMineSweeper");
	window.setFramerateLimit(60);
	Input& input = Input::getInstance();
	int waiting_tick_amount = 100;
	int waiting_tick_counter = 0;


	sf::Font font;
	if(not font.openFromFile(SOURCE_DIR"/assets/PurisaBold.ttf"))
	{
		throw std::runtime_error("Can't find font!");
	}

	sf::Text play_text(font, "Play!", 70);
	sf::Text exit_text(font, "Exit", 70);
	sf::Text client_name_text(font, "", 25);
	sf::Text opponent_name_text(font, "", 25);
	sf::Text waiting_text(font, "Waiting.", 70);

	auto playTextRect = play_text.getGlobalBounds();
	auto exitTextRect = exit_text.getGlobalBounds();
	auto waitingTextRect = waiting_text.getGlobalBounds();

	play_text.setPosition(sf::Vector2f{400.0f - playTextRect.size.x / 2.0f, 600.0f * 1.0f / 3.0f - playTextRect.size.y / 2.0f });
	exit_text.setPosition(sf::Vector2f{400.0f - exitTextRect.size.x / 2.0f, 600.0f * 2.0f / 3.0f - exitTextRect.size.y / 2.0f });
	waiting_text.setPosition(sf::Vector2f{400.0f - waitingTextRect.size.x / 2.0f, 300.0f - waitingTextRect.size.y / 2.0f });
	opponent_name_text.setPosition(sf::Vector2f(450,0));
	input.setInputType(InputType::GET_NAME);

	while(not input.hasMessageReceived());

	client_name_text.setString("name: " + input.getCallbackMessage());
	input.setInputType(InputType::WAITING);

	bool opponentNameSet = false, hiddenGridSet = false;
	std::array<GridCell, 100> shown_grid, hidden_grid;
	std::fill(shown_grid.begin(), shown_grid.end(), HIDDEN);
	std::fill(hidden_grid.begin(), hidden_grid.end(), EMPTY);

    while (window.isOpen()) {
        while (const auto e = window.pollEvent()) {
            if (e->is<sf::Event::Closed>())
			{
				window.close();
				if(mode == NORMAL or mode == PLAYING)
					input.setInputType(InputType::EXIT);
			}
			else if(const auto* mouseEvent = e->getIf<sf::Event::MouseButtonPressed>())
			{
				auto playTextRect = play_text.getGlobalBounds();
				auto exitTextRect = exit_text.getGlobalBounds();
				if(mouseEvent->button == sf::Mouse::Button::Left)
				{
					if(mode == NORMAL and playTextRect.contains(static_cast<sf::Vector2f>(mouseEvent->position)))
					{
						// send msg play
						if(mode != DISCONNECTED)
						{
							input.setInputType(InputType::PLAY);
						}

					}
					else if(mode == NORMAL and exitTextRect.contains(static_cast<sf::Vector2f>(mouseEvent->position)))
					{
						input.setInputType(InputType::EXIT);
						window.close();
					}
				}
			}
        }
		if(mode == WAITING and ++waiting_tick_counter == waiting_tick_amount)
		{
			waiting_tick_counter= 0;
			switch (waiting_text.getString().getSize())
			{
			case 8:
				waiting_text.setString("Waiting. .");
				break;
			case 10:
				waiting_text.setString("Waiting. . .");
				break;
			default:
				waiting_text.setString("Waiting.");
				break;
			}
		}
		if(mode == PLAYING)
		{
			if(not opponentNameSet)
			{
				input.setInputType(InputType::GET_OPPONENT_NAME);
				while(not input.hasMessageReceived());
				std::string val;
				std::stringstream ss(input.getCallbackMessage());
				ss >> val;
				if(val == "Success!")
				{
					ss >> val;
					opponent_name_text.setString("opponent: " + val);
					input.setInputType(InputType::WAITING);
					opponentNameSet = true;
				}
			}
			if(not hiddenGridSet)
			{
				input.setInputType(InputType::GET_HIDDEN_GRID);

				while(not input.hasMessageReceived());

				auto grid_string = input.getCallbackMessage();

				std::stringstream ss(grid_string);
				std::string string;
				int index = 0;
				while(ss >> string)
				{
					if(string == "MINE")
					{
						hidden_grid[index] = MINE;
					}
					index++;
				}
				

				input.setInputType(InputType::WAITING);
				hiddenGridSet = true;
			}
		}

        window.clear(sf::Color(20,20,20));
		if(mode == NORMAL)
		{
			window.draw(play_text);
			window.draw(exit_text);
			window.draw(client_name_text);
		}
		else if(mode == WAITING)
		{
			window.draw(waiting_text);
		}
		else if(mode == PLAYING)
		{
			window.draw(client_name_text);
			window.draw(opponent_name_text);
			
		}
        window.display();

    }


	thread.join();
  }
  catch (std::exception& e)
  {
    std::cerr << e.what() << std::endl;
  }

  return 0;
}