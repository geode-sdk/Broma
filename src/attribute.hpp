#pragma once

#include <tao/pegtl.hpp>
using namespace tao::pegtl;

#include "basic_components.hpp"
#include "state.hpp"

namespace broma {
	/// @brief The inner portion of an attribute.
	///
	/// This includes anything within the double brackets (`[[...]]`).
	template <typename Name, typename ...Parse>
	struct basic_attribute : seq<
			Name,
			one<'('>,
			if_then_else<
				at<one<')'>>,
				success,
				seq<Parse...>
			>,
			one<')'>
		> {};

	struct docs_literal : until<eolf> {};
	struct docs_attribute : seq<ascii::string<'/', '/', '/'>, tagged_rule<docs_attribute, docs_literal> > {};

	// seq<ascii::string<'/', '*'>, tagged_rule<docs_attribute, string_literal>, until<seq<ascii::string<'*', '/'>>>> /*basic_attribute<TAO_PEGTL_KEYWORD("docs"), tagged_rule<docs_attribute, string_literal>>*/ {};
	struct depends_attribute : basic_attribute<TAO_PEGTL_KEYWORD("depends"),
		list<seq<sep, tagged_rule<depends_attribute, qualified>, sep>, one<','>>
	> {};

	template <typename Attribute>
	struct platform_list : seq<
		sep,
		list<
			opt<
				sep,
				tagged_platform<Attribute>,
				sep
			>,
			one<','>
		>,
		sep
	> {};

	/// @brief Rule tag for platforms written with a leading '!' (subtracted in the final set).
	template <typename Attribute>
	struct negated {};

	/// @brief Rule tag for an empty platform list, e.g. `[[link()]]`.
	template <typename Attribute>
	struct attribute_reset : success {};

	/// @brief A platform, or a platform with a leading '!' to remove it.
	template <typename Attribute>
	struct platform_item : sor<
		if_must<one<'!'>, sep, tagged_platform<negated<Attribute>>>,
		tagged_platform<Attribute>
	> {};

	template <typename Attribute>
	struct negatable_platform_list : seq<
		sep,
		list<opt<sep, platform_item<Attribute>, sep>, one<','>>,
		sep
	> {};

	template <typename Name, typename Attribute>
	struct platform_attribute : seq<
		Name,
		one<'('>,
		sep,
		if_then_else<
			at<one<')'>>,
			attribute_reset<Attribute>,
			negatable_platform_list<Attribute>
		>,
		one<')'>
	> {};

	struct link_attribute : platform_attribute<TAO_PEGTL_KEYWORD("link"), link_attribute> {};

	struct missing_attribute : basic_attribute<TAO_PEGTL_KEYWORD("missing"), tagged_rule<missing_attribute,
		seq<
			rule_begin<missing_attribute>,
			opt<platform_list<missing_attribute>>
		>
	>> {};

	struct unhookable_attribute : platform_attribute<TAO_PEGTL_KEYWORD("unhookable"), unhookable_attribute> {};

	struct since_attribute : basic_attribute<TAO_PEGTL_KEYWORD("since"), tagged_rule<since_attribute, string_literal>> {};

	struct renamed_from_attribute : basic_attribute<TAO_PEGTL_KEYWORD("renamed_from"),
		list<seq<sep, tagged_rule<renamed_from_attribute, identifier>, sep>, one<','>>
	> {};

	/// @brief All allowed Broma attributes as `[[attr(...)]]`.
	///
	/// Includes the following as of current:
	/// `depends(...)`, `link(...)`, `missing(...)`, `since(...)`, `renamed_from(...)`, `unhookable(...)`.
	struct attribute_normal :
		seq<
			ascii::string<'[', '['>,
			if_then_else<
				at<ascii::string<']', ']'>>,
				success,
				list<
					seq<
						sep,
						sor<depends_attribute, link_attribute, missing_attribute, since_attribute, renamed_from_attribute, unhookable_attribute>,
						sep
					>,
					one<','>
				>
			>,
			ascii::string<']', ']'>
		> {};

	struct attribute : seq<
		sep,
		opt<list<docs_attribute, sep>>,
		sep,
		opt<attribute_normal>
	> {};

	// depends

	template <>
	struct run_action<tagged_rule<depends_attribute, qualified>> {
		template <typename T>
		static void apply(T& input, Root* root, ScratchData* scratch) {
			scratch->wip_attributes.depends.push_back(input.string());
		}
	};

	// docs

	template <>
	struct run_action<tagged_rule<docs_attribute, docs_literal>> {
		template <typename T>
		static void apply(T& input, Root* root, ScratchData* scratch) {
			scratch->wip_attributes.docs += input.string() + '\n';
		}
	};

	// link

	template <>
	struct run_action<attribute_reset<link_attribute>> {
		template <typename T>
		static void apply(T& input, Root* root, ScratchData* scratch) {
			scratch->wip_attributes.links = Platform::None;
		}
	};

	template <>
	struct run_action<tagged_platform<link_attribute>> {
		template <typename T>
		static void apply(T& input, Root* root, ScratchData* scratch) {
			scratch->wip_attributes.links |= str_to_platform(input.string());
		}
	};

	template <>
	struct run_action<tagged_platform<negated<link_attribute>>> {
		template <typename T>
		static void apply(T& input, Root* root, ScratchData* scratch) {
			scratch->wip_attributes.links &= ~str_to_platform(input.string());
		}
	};

	// missing

	template <>
	struct run_action<rule_begin<missing_attribute>> {
		template <typename T>
		static void apply(T& input, Root* root, ScratchData* scratch) {
			// no reset
		}
	};

	template <>
	struct run_action<tagged_platform<missing_attribute>> {
		template <typename T>
		static void apply(T& input, Root* root, ScratchData* scratch) {
			scratch->wip_attributes.missing |= str_to_platform(input.string());
		}
	};

	// unhookable

	template <>
	struct run_action<attribute_reset<unhookable_attribute>> {
		template <typename T>
		static void apply(T& input, Root* root, ScratchData* scratch) {
			scratch->wip_attributes.unhookable = Platform::None;
		}
	};

	template <>
	struct run_action<tagged_platform<unhookable_attribute>> {
		template <typename T>
		static void apply(T& input, Root* root, ScratchData* scratch) {
			scratch->wip_attributes.unhookable |= str_to_platform(input.string());
		}
	};

	template <>
	struct run_action<tagged_platform<negated<unhookable_attribute>>> {
		template <typename T>
		static void apply(T& input, Root* root, ScratchData* scratch) {
			scratch->wip_attributes.unhookable &= ~str_to_platform(input.string());
		}
	};

	// since

	template <>
	struct run_action<tagged_rule<since_attribute, string_literal>> {
		template <typename T>
		static void apply(T& input, Root* root, ScratchData* scratch) {
			scratch->wip_attributes.since = input.string().substr(1, input.string().size() - 2);
		}
	};

	// renamed_from

	template <>
	struct run_action<tagged_rule<renamed_from_attribute, identifier>> {
		template <typename T>
		static void apply(T& input, Root* root, ScratchData* scratch) {
			scratch->wip_attributes.renamed_from.push_back(input.string());
		}
	};

} // namespace broma
