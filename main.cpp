#include "SFML/Graphics.hpp"
#include "SFML/Network.hpp"
#include <iostream>
#include <string>
#include <vector>

// Game constants
const int SCREEN_WIDTH = 800;
const int SCREEN_HEIGHT = 600;
const float PADDLE_WIDTH = 20.f;
const float PADDLE_HEIGHT = 100.f;
const float BALL_RADIUS = 10.f;
const float PADDLE_SPEED = 400.f;

// Game state structure to send over the network
struct GameState {
    float ball_x, ball_y;
    float paddle1_y, paddle2_y;
    int score1, score2;
};

// Overload SFML's packet extraction and insertion operators for our GameState struct
sf::Packet& operator <<(sf::Packet& packet, const GameState& state) {
    return packet << state.ball_x << state.ball_y << state.paddle1_y << state.paddle2_y << state.score1 << state.score2;
}

sf::Packet& operator >>(sf::Packet& packet, GameState& state) {
    return packet >> state.ball_x >> state.ball_y >> state.paddle1_y >> state.paddle2_y >> state.score1 >> state.score2;
}

void runServer() {
    sf::TcpListener listener;
    if (listener.listen(53000) != sf::Socket::Status::Done) {
        std::cerr << "Server: Failed to listen on port 53000" << std::endl;
        return;
    }
    std::cout << "Server: Listening for a client..." << std::endl;

    sf::TcpSocket client;
    if (listener.accept(client) != sf::Socket::Status::Done) {
        std::cerr << "Server: Failed to accept client" << std::endl;
        return;
    }
    auto remoteAddr = client.getRemoteAddress();
    if (remoteAddr) {
        std::cout << "Server: Client connected from " << remoteAddr.value().toString() << std::endl;
    }
    client.setBlocking(false);

    sf::RenderWindow window(sf::VideoMode({SCREEN_WIDTH, SCREEN_HEIGHT}), "Pong Server");
    window.setFramerateLimit(60);

    sf::RectangleShape paddle1(sf::Vector2f(PADDLE_WIDTH, PADDLE_HEIGHT));
    paddle1.setPosition({0, SCREEN_HEIGHT / 2 - PADDLE_HEIGHT / 2});

    sf::RectangleShape paddle2(sf::Vector2f(PADDLE_WIDTH, PADDLE_HEIGHT));
    paddle2.setPosition({SCREEN_WIDTH - PADDLE_WIDTH, SCREEN_HEIGHT / 2 - PADDLE_HEIGHT / 2});

    sf::CircleShape ball(BALL_RADIUS);
    ball.setPosition({SCREEN_WIDTH / 2 - BALL_RADIUS, SCREEN_HEIGHT / 2 - BALL_RADIUS});

    sf::Font font;
    if (!font.openFromFile("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) {
        // A common fallback path. If this fails, you might need to specify a path for your system.
        if (!font.openFromFile("/System/Library/Fonts/Supplemental/Arial.ttf")) {
             std::cerr << "Could not load font!" << std::endl;
        }
    }

    sf::Text scoreText(font);
    scoreText.setCharacterSize(50);
    scoreText.setFillColor(sf::Color::White);
    scoreText.setPosition({SCREEN_WIDTH / 2 - 50, 10});

    GameState state;
    state.score1 = 0;
    state.score2 = 0;

    sf::Vector2f ballVelocity(-250.f, -250.f);
    sf::Clock clock;

    while (window.isOpen()) {
        float dt = clock.restart().asSeconds();
        std::optional<sf::Event> event;
        while ((event = window.pollEvent())) {
            if (event->is<sf::Event::Closed>())
                window.close();
        }

        // Handle Player 1 (Server) input
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W) && paddle1.getPosition().y > 0) {
            paddle1.move({0, -PADDLE_SPEED * dt});
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S) && paddle1.getPosition().y < SCREEN_HEIGHT - PADDLE_HEIGHT) {
            paddle1.move({0, PADDLE_SPEED * dt});
        }

        // Receive client's paddle position
        sf::Packet receivePacket;
        if (client.receive(receivePacket) == sf::Socket::Status::Done) {
            float p2y;
            receivePacket >> p2y;
            paddle2.setPosition({paddle2.getPosition().x, p2y});
        }

        // Ball physics
        ball.move(ballVelocity * dt);

        // Collision with top/bottom walls
        if (ball.getPosition().y <= 0 || ball.getPosition().y >= SCREEN_HEIGHT - 2 * BALL_RADIUS) {
            ballVelocity.y = -ballVelocity.y;
        }

        // Collision with paddles
        if (ball.getGlobalBounds().findIntersection(paddle1.getGlobalBounds()) || ball.getGlobalBounds().findIntersection(paddle2.getGlobalBounds())) {
            ballVelocity.x = -ballVelocity.x;
        }

        // Score
        if (ball.getPosition().x < 0) {
            state.score2++;
            ball.setPosition({SCREEN_WIDTH / 2 - BALL_RADIUS, SCREEN_HEIGHT / 2 - BALL_RADIUS});
        }
        if (ball.getPosition().x > SCREEN_WIDTH) {
            state.score1++;
            ball.setPosition({SCREEN_WIDTH / 2 - BALL_RADIUS, SCREEN_HEIGHT / 2 - BALL_RADIUS});
        }

        // Update state
        state.ball_x = ball.getPosition().x;
        state.ball_y = ball.getPosition().y;
        state.paddle1_y = paddle1.getPosition().y;
        state.paddle2_y = paddle2.getPosition().y;

        // Send state to client
        sf::Packet sendPacket;
        sendPacket << state;
        (void)client.send(sendPacket);

        // Update score text
        scoreText.setString(std::to_string(state.score1) + " - " + std::to_string(state.score2));

        // Drawing
        window.clear(sf::Color::Black);
        window.draw(paddle1);
        window.draw(paddle2);
        window.draw(ball);
        window.draw(scoreText);
        window.display();
    }
}

void runClient(const std::string& serverIp) {
    sf::TcpSocket socket;
    auto ipAddress = sf::IpAddress::resolve(serverIp);
    if (!ipAddress || socket.connect(ipAddress.value(), 53000) != sf::Socket::Status::Done) {
        std::cerr << "Client: Failed to connect to server " << serverIp << std::endl;
        return;
    }
    std::cout << "Client: Connected to server" << std::endl;
    socket.setBlocking(false);

    sf::RenderWindow window(sf::VideoMode({SCREEN_WIDTH, SCREEN_HEIGHT}), "Pong Client");
    window.setFramerateLimit(60);

    sf::RectangleShape paddle1(sf::Vector2f(PADDLE_WIDTH, PADDLE_HEIGHT));
    sf::RectangleShape paddle2(sf::Vector2f(PADDLE_WIDTH, PADDLE_HEIGHT));
    sf::CircleShape ball(BALL_RADIUS);
    
    paddle1.setPosition({0, SCREEN_HEIGHT / 2 - PADDLE_HEIGHT / 2});
    paddle2.setPosition({SCREEN_WIDTH - PADDLE_WIDTH, SCREEN_HEIGHT / 2 - PADDLE_HEIGHT / 2});

    sf::Font font;
    if (!font.openFromFile("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) {
        if (!font.openFromFile("/System/Library/Fonts/Supplemental/Arial.ttf")) {
             std::cerr << "Could not load font!" << std::endl;
        }
    }

    sf::Text scoreText(font);
    scoreText.setCharacterSize(50);
    scoreText.setFillColor(sf::Color::White);
    scoreText.setPosition({SCREEN_WIDTH / 2 - 50, 10});

    GameState state;
    sf::Clock clock;

    while (window.isOpen()) {
        float dt = clock.restart().asSeconds();
        std::optional<sf::Event> event;
        while ((event = window.pollEvent())) {
            if (event->is<sf::Event::Closed>())
                window.close();
        }

        // Handle Player 2 (Client) input
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up) && paddle2.getPosition().y > 0) {
            paddle2.move({0, -PADDLE_SPEED * dt});
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down) && paddle2.getPosition().y < SCREEN_HEIGHT - PADDLE_HEIGHT) {
            paddle2.move({0, PADDLE_SPEED * dt});
        }

        // Send our paddle position to the server
        sf::Packet sendPacket;
        sendPacket << paddle2.getPosition().y;
        (void)socket.send(sendPacket);

        // Receive game state from server
        sf::Packet receivePacket;
        if (socket.receive(receivePacket) == sf::Socket::Status::Done) {
            receivePacket >> state;
            ball.setPosition({state.ball_x, state.ball_y});
            paddle1.setPosition({paddle1.getPosition().x, state.paddle1_y});
            // We set our own paddle position based on server state for correction,
            // but we still control it locally for responsiveness.
            paddle2.setPosition({paddle2.getPosition().x, state.paddle2_y}); 
            scoreText.setString(std::to_string(state.score1) + " - " + std::to_string(state.score2));
        }

        // Drawing
        window.clear(sf::Color::Black);
        window.draw(paddle1);
        window.draw(paddle2);
        window.draw(ball);
        window.draw(scoreText);
        window.display();
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " server | client <server_ip>" << std::endl;
        return 1;
    }

    std::string mode = argv[1];
    if (mode == "server") {
        runServer();
    } else if (mode == "client") {
        if (argc < 3) {
            std::cerr << "Usage: " << argv[0] << " client <server_ip>" << std::endl;
            return 1;
        }
        runClient(argv[2]);
    } else {
        std::cerr << "Unknown mode: " << mode << std::endl;
        return 1;
    }

    return 0;
}
