#include <iostream>
#include <memory>
#include <utility>
#include <vector>

class Animal {
public:
    virtual ~Animal() = default;
    virtual void speak() const = 0;
};

class Dog : public Animal {
public:
    void speak() const override {
        std::cout << "Dog: Woof woof!\n";
    }
};

class Cat : public Animal {
public:
    void speak() const override {
        std::cout << "Cat: Meow~\n";
    }
};

class Zoo {
public:
    void addAnimal(std::unique_ptr<Animal> animal) {
        if (animal) {
            animals_.push_back(std::move(animal));
        }
    }

    void speakAll() const {
        for (const auto& animal : animals_) {
            animal->speak();
        }
    }

private:
    std::vector<std::unique_ptr<Animal>> animals_;
};

// 功能要求（二）：不修改 Zoo 类
class Bird : public Animal {
public:
    void speak() const override {
        std::cout << "Bird: Chirp chirp!\n";
    }
};

class WolfDog : public Dog {
public:
    void speak() const override {
        std::cout << "WolfDog: Awoooooo!\n";
    }
};

int main() {
    Zoo zoo;
    zoo.addAnimal(std::make_unique<Dog>());
    zoo.addAnimal(std::make_unique<Cat>());

    std::cout << "[Part 1] Dog and Cat\n";
    zoo.speakAll();

    zoo.addAnimal(std::make_unique<Bird>());
    zoo.addAnimal(std::make_unique<WolfDog>());

    std::cout << "\n[Part 2] Add Bird and WolfDog (Zoo is unchanged)\n";
    zoo.speakAll();

    return 0;
}