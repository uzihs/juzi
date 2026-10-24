#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <memory>
#include <vector>

// Adapted from wolfsound::ParameterHolder (WolfSound C++ Utils, MIT License, Copyright (c) 2024 Jan Wilczek):
// https://github.com/JanWilczek/wolfsound-dsp-utils/blob/main/src/include/wolfsound/juce/wolfsound_ParameterHolder.hpp

namespace juzi
{

// Type-erased collection of strongly-typed parameters that replaces AudioProcessorValueTreeState.
//
// Individual parameters are accessed through the typed references returned by Builder::add(); the holder only
// supports visiting every parameter (e.g. for state serialisation). Visitor must declare a virtual
// visit (ParameterClass&) overload for every parameter class stored in the holder.
template <class Visitor> class ParameterHolder
{
    class TypeErasedParameter
    {
    public:
        template <class Parameter>
        explicit TypeErasedParameter (Parameter& p) : impl (std::make_unique<ParameterModel<Parameter>> (p))
        {
        }

        void accept (Visitor& v) const { impl->accept (v); }

    private:
        class ParameterConcept
        {
        public:
            ParameterConcept () = default;
            virtual ~ParameterConcept () = default;
            ParameterConcept (const ParameterConcept&) = delete;
            ParameterConcept& operator= (const ParameterConcept&) = delete;
            ParameterConcept (ParameterConcept&&) = delete;
            ParameterConcept& operator= (ParameterConcept&&) = delete;

            virtual void accept (Visitor& v) const = 0;
        };

        template <class Parameter> class ParameterModel final : public ParameterConcept
        {
        public:
            explicit ParameterModel (Parameter& p) : parameter (p) {}

            void accept (Visitor& v) const override { v.visit (parameter.get ()); }

        private:
            std::reference_wrapper<Parameter> parameter;
        };

        std::unique_ptr<ParameterConcept> impl;
    };

public:
    // Creates parameters and hands their ownership to an AudioProcessor in build().
    class Builder
    {
    public:
        template <class Parameter, class... Args> Parameter& add (Args&&... args)
        {
            auto parameter = std::make_unique<Parameter> (std::forward<Args> (args)...);
            auto& ref = *parameter;
            parametersForHolder.emplace_back (ref);
            parameters.push_back (std::move (parameter));
            return ref;
        }

        // Consumes the builder: call as std::move (builder).build (processor).
        ParameterHolder build (juce::AudioProcessor& processor) &&
        {
            for (auto& parameter : parameters)
                processor.addParameter (parameter.release ());

            return ParameterHolder{std::move (parametersForHolder)};
        }

    private:
        std::vector<std::unique_ptr<juce::AudioProcessorParameter>> parameters;
        std::vector<TypeErasedParameter> parametersForHolder;
    };

    ParameterHolder () = default;

    void accept (Visitor& v) const
    {
        for (const auto& parameter : parameters)
            parameter.accept (v);
    }

private:
    explicit ParameterHolder (std::vector<TypeErasedParameter> p) : parameters (std::move (p)) {}

    std::vector<TypeErasedParameter> parameters;
};

// Visitor base for all parameter classes shipped with JUCE.
struct JuceParameterVisitor
{
    JuceParameterVisitor () = default;
    virtual ~JuceParameterVisitor () = default;
    JuceParameterVisitor (const JuceParameterVisitor&) = delete;
    JuceParameterVisitor& operator= (const JuceParameterVisitor&) = delete;
    JuceParameterVisitor (JuceParameterVisitor&&) = delete;
    JuceParameterVisitor& operator= (JuceParameterVisitor&&) = delete;

    virtual void visit (juce::AudioParameterBool&) = 0;
    virtual void visit (juce::AudioParameterFloat&) = 0;
    virtual void visit (juce::AudioParameterInt&) = 0;
    virtual void visit (juce::AudioParameterChoice&) = 0;
};

using JuceParameterHolder = ParameterHolder<JuceParameterVisitor>;

} // namespace juzi
